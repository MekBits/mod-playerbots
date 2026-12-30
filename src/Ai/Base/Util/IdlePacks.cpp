/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IdlePacks.h"

#include <algorithm>

#include "CharmInfo.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "Group.h"
#include "IdlePackRules.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "MotionMaster.h"
#include "PathGenerator.h"
#include "Pet.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TankMember.h"
#include "TrashFightValue.h"
#include "World.h"

namespace
{
using IdlePackRules::Point;

constexpr uint32 READ_MS = 1000;        // the search for creatures and each path search run at most this often
constexpr uint32 PATH_STALE_MS = 3000;  // a path read of a target that nobody asked about is dropped after this
constexpr float TAUNT_YD = 30.0f;
constexpr float LEG_END_YD = 0.1f;  // how far the last move's end may be from the leg's end and still be the leg
constexpr uint32 PET_MS = 250;      // the pet is looked at no more often than this
constexpr float PET_CAST_YD = 30.0f;
uint32 const CASTER_PETS[] = {416, 510, 37994};  // imp and water elementals: PetAI keeps them at spell range
constexpr uint32 DETOUR_MISSED_MS = 3000;  // a way round that was not found is not looked for sooner again
constexpr uint32 DETOUR_KEEP_MS = 5000;    // a way round that nobody asked for this long is dropped
constexpr float DETOUR_MAX_YD = 60.0f;
constexpr float DETOUR_STRETCH = 2.0f;     // a leg's path may be this many times its straight length
char const* const TAUNT_SPELLS[] = {"taunt", "growl", "hand of reckoning", "dark command"};

IdlePacksState& State(PlayerbotAI* botAI)
{
    return botAI->GetAiObjectContext()->GetValue<IdlePacksState>("idle packs")->RefGet();
}

Point At(WorldObject const* object) { return {object->GetPositionX(), object->GetPositionY(), object->GetPositionZ()}; }

TrashFight const& View(PlayerbotAI* botAI)
{
    return botAI->GetAiObjectContext()->GetValue<TrashFight>("trash fight")->RefGet();
}

// An instance without a boss or a dungeon clear: the only place where the pack check runs.
bool Applies(PlayerbotAI* botAI)
{
    Map* map = botAI->GetBot()->GetMap();
    return map && map->IsDungeon() && View(botAI).applies;
}

// A target already in combat is a fight too: the view is up to 250 ms old and can say "no fight" on the first tick
// after the pull.
bool InTrashFight(PlayerbotAI* botAI, Unit* target = nullptr)
{
    return Applies(botAI) && (View(botAI).fight || (target && target->IsInCombat()));
}

// A creature that attacks a unit that comes within its range, as the core's proximity aggro has it. Stealth is
// ignored: a rogue that stealths mid-approach must not make the pack vanish from the check.
bool IsIdle(Unit* mover, Creature* creature)
{
    return creature->IsAlive() && !creature->IsEngaged() && !creature->IsInEvadeMode() &&
           creature->HasReactState(REACT_AGGRESSIVE) && !creature->IsCivilian() && !creature->IsImmuneToPC() &&
           creature->IsHostileTo(mover) && !creature->IsNeutralToAll() && creature->CanSeeOrDetect(mover, true);
}

// The core's call for help brings this creature into the group's fight: it can assist a mob of the fight within the
// assistance radius. It comes wherever the bot walks, so it is no pack to stay out of.
bool IsCalledIn(PlayerbotAI* botAI, Creature* creature, GuidVector const& fight)
{
    float const radius = sWorld->getFloatConfig(CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS);
    for (ObjectGuid const& guid : fight)
    {
        Unit* unit = botAI->GetUnit(guid);
        Creature* caller = unit ? unit->ToCreature() : nullptr;
        if (radius <= 0.0f || !caller || !caller->IsAlive() || caller->IsPet() || caller->IsCharmed() ||
            caller->HasFlagsExtra(CREATURE_FLAG_EXTRA_DONT_CALL_ASSISTANCE))
            continue;

        Unit* victim = caller->GetVictim();
        Player* player = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (player && botAI->GetBot()->IsInSameRaidWith(player) &&
            Acore::AnyAssistCreatureInRangeCheck(caller, victim, radius)(creature))
            return true;
    }

    return false;
}

// The idle creatures of one reading, with what is needed to test sight to each.
struct Packs
{
    std::vector<Creature*> creatures;
    std::vector<IdlePackRules::Reach> reaches;
    std::vector<float> sightOffsets;

    // IsWithinLOS raises the point by the creature's own height; aim at the bot's height instead, as the core does.
    bool Sees(std::size_t pack, Point const& at) const
    {
        return creatures[pack]->IsWithinLOS(at.x, at.y, at.z + sightOffsets[pack]);
    }
};

// Reads the idle creatures: the search runs at most once a second, their state and position are read now. A creature
// that could attack the mover (the bot or its pet) where it stands is left out, so nobody is trapped by it, and so is
// one the fight calls in.
void Collect(PlayerbotAI* botAI, Unit* mover, WorldObject* goal, Packs& packs)
{
    IdlePacksState& state = State(botAI);

    uint32 const now = getMSTime();
    if (!state.searched || now - state.searched >= READ_MS)
    {
        state.searched = now;
        state.creatures.clear();
        for (ObjectGuid const& guid :
             botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get())
        {
            Unit* unit = botAI->GetUnit(guid);
            if (unit && unit->IsCreature())
                state.creatures.push_back(guid);
        }
    }

    // The target too: the view is up to 250 ms old and can lack it on the first tick after the pull.
    GuidVector fight = botAI->GetAiObjectContext()->GetValue<TrashFight>("trash fight")->RefGet().mobs;
    if (Unit* target = goal->ToUnit())
        fight.push_back(target->GetGUID());

    Point const moverAt = At(mover);
    for (ObjectGuid const& guid : state.creatures)
    {
        Unit* unit = botAI->GetUnit(guid);
        Creature* creature = unit ? unit->ToCreature() : nullptr;
        if (!creature || !IsIdle(mover, creature) || IsCalledIn(botAI, creature, fight))
            continue;

        IdlePackRules::Reach reach;
        reach.center = At(creature);
        reach.range = creature->GetAggroRange(mover) + creature->m_CombatDistance;
        reach.height = CREATURE_Z_ATTACK_RANGE + creature->m_CombatDistance;
        reach.sizes = creature->GetObjectSize() + mover->GetObjectSize();
        reach.flies = creature->CanFly();
        if (reach.range <= 0.0f)
            continue;

        float const offset = mover->GetCollisionHeight() - creature->GetCollisionHeight();
        if (IdlePackRules::Inside(reach, moverAt,
                                  [&](Point const& at) { return creature->IsWithinLOS(at.x, at.y, at.z + offset); }))
            continue;

        packs.creatures.push_back(creature);
        packs.reaches.push_back(reach);
        packs.sightOffsets.push_back(offset);
    }
}

IdlePackRules::Cut SafeLength(Packs const& packs, std::vector<Point> const& route)
{
    return IdlePackRules::SafeLength(route, packs.reaches,
                                     [&packs](std::size_t pack, Point const& at) { return packs.Sees(pack, at); });
}

std::vector<Point> Points(Movement::PointsArray const& path)
{
    std::vector<Point> points;
    for (G3D::Vector3 const& point : path)
        points.push_back({point.x, point.y, point.z});

    return points;
}

// The straight line from the mover to a point is cut by an idle pack.
bool IsLineCut(Unit* mover, Packs const& packs, Point const& to)
{
    return !packs.reaches.empty() && SafeLength(packs, {At(mover), to}).cut;
}

float ReachRange(PlayerbotAI* botAI)
{
    return PlayerbotAI::IsRanged(botAI->GetBot()) ? botAI->GetRange("spell") : sPlayerbotAIConfig.MeleeDistance;
}

// What ReachTargetAction::isUseful asks, and for a melee bot also the core's own melee range, which is longer: it
// hits a mob at the safe edge and must not drop it.
bool InReach(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    return bot->IsWithinCombatRange(target, ReachRange(botAI)) ||
           (!PlayerbotAI::IsRanged(bot) && bot->IsWithinMeleeRange(target));
}

// The victim is the bot himself or another player who tanks.
bool IsOnTank(Player* bot, Unit* victim)
{
    Player* player = victim->ToPlayer();
    return victim == bot ||
           (player && WaitForTank::IsTankMember(player, PlayerbotAI::GetMainTankGuid(bot->GetGroup())));
}

// A tank turns to a mob he can taunt now: it is on a non-tank, within 30 yd, and a taunt is ready. CanCastSpell is
// true out of range, so the distance is asked apart.
bool CanTauntNow(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsTank(bot) || bot->GetExactDist(target) > TAUNT_YD)
        return false;

    Unit* victim = target->GetVictim();
    if (!victim || IsOnTank(bot, victim))
        return false;

    for (char const* name : TAUNT_SPELLS)
    {
        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
        if (spellId && botAI->CanCastSpell(spellId, target))
            return true;
    }

    return false;
}

// An aura such as Warbringer lets the spell be cast in combat, as Spell::CheckCast reads it.
bool AllowsCombatUse(Player* bot, SpellInfo const* info)
{
    for (AuraEffect const* effect : bot->GetAuraEffectsByType(SPELL_AURA_ABILITY_IGNORE_AURASTATE))
        if (effect->GetMiscValue() == 1 && effect->IsAffectedOnSpell(info))
            return true;

    return false;
}

// The spell is known and ready, the target stands inside its range, and nothing but the pack check (or a stance change
// that a prerequisite makes) keeps it from going off. CanCastSpell is not used: it fails a charge from Defensive Stance
// (SPELL_FAILED_ONLY_SHAPESHIFT).
bool CouldCastNow(PlayerbotAI* botAI, Unit* target, std::string const& spell)
{
    Player* bot = botAI->GetBot();
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId && bot->HasSpell(spellId) ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || bot->GetSpellHistory()->HasCooldown(spellId) ||
        !bot->IsWithinCombatRange(target, bot->GetSpellMaxRangeForTarget(target, info)) ||
        bot->GetExactDist(target) < bot->GetSpellMinRangeForTarget(target, info))
        return false;

    Unit* oldSelection = bot->GetSelectedUnit();
    Spell* cast = new Spell(bot, info, TRIGGERED_IGNORE_POWER_AND_REAGENT_COST);
    cast->m_targets.SetUnitTarget(target);
    SpellCastResult const result = cast->CheckCast(true);
    delete cast;
    if (oldSelection)
        bot->SetSelection(oldSelection->GetGUID());

    switch (result)
    {
        case SPELL_CAST_OK:
        case SPELL_FAILED_NOT_INFRONT:
        case SPELL_FAILED_UNIT_NOT_INFRONT:
        case SPELL_FAILED_MOVING:
        case SPELL_FAILED_TRY_AGAIN:
            return true;
        case SPELL_FAILED_NOT_SHAPESHIFT:
        case SPELL_FAILED_ONLY_SHAPESHIFT:
            // The stance check hides the combat check; a charge is out of combat unless an aura allows it.
            return !(bot->IsInCombat() && !info->CanBeUsedInCombat() && !AllowsCombatUse(bot, info));
        default:
            return false;
    }
}

// The route to the goal, as ReachCombatTo walks it but the whole way, cut where an idle pack cuts it. No path is
// not cut.
IdlePackRules::Cut ReadRoute(Unit* mover, WorldObject* goal, float standOff, Packs const& packs)
{
    PathGenerator path(mover);
    path.CalculatePath(goal->GetPositionX(), goal->GetPositionY(), goal->GetPositionZ(), false);
    int const usable = PATHFIND_NORMAL | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT;
    if (!(path.GetPathType() & usable) || path.GetPath().size() < 2)
        return {};

    path.ShortenPathUntilDist(G3D::Vector3(goal->GetPositionX(), goal->GetPositionY(), goal->GetPositionZ()), standOff);

    return SafeLength(packs, Points(path.GetPath()));
}

// An idle pack cuts the mover's route to `standOff` from the goal. The mover is the bot or its pet.
bool IsRouteCut(PlayerbotAI* botAI, Unit* mover, WorldObject* goal, float standOff)
{
    // The cached read goes first, so a blocked mob rebuilds the idle list once a second and not on every tick.
    IdlePacksState& state = State(botAI);
    uint32 const now = getMSTime();
    ObjectGuid const from = mover->GetGUID();
    ObjectGuid const guid = goal->GetGUID();
    // Within the stand-off and in sight the mover need not walk.
    if (mover->GetExactDist(goal) <= standOff && mover->IsWithinLOSInMap(goal))
        return false;

    std::erase_if(state.paths, [now](auto const& read) { return now - read.read >= PATH_STALE_MS; });
    for (IdlePacksState::PathRead const& read : state.paths)
        if (read.mover == from && read.target == guid && now - read.read < READ_MS)
            return read.cut;

    Packs packs;
    Collect(botAI, mover, goal, packs);

    // A path is searched only when a pack could cut it: its range comes within twice the distance to the goal.
    Point const moverAt = At(mover);
    float const distance = mover->GetExactDist(goal);
    bool const near = std::any_of(packs.reaches.begin(), packs.reaches.end(), [&](IdlePackRules::Reach const& reach)
                                  { return IdlePackRules::Near(reach, moverAt, distance); });
    // "No pack near" is kept for a pet only: it is asked four times a second.
    if (!near && mover == botAI->GetBot())
        return false;

    bool const cut = near && ReadRoute(mover, goal, standOff, packs).cut;
    std::erase_if(state.paths, [from, guid](auto const& read) { return read.mover == from && read.target == guid; });
    state.paths.push_back({from, guid, cut, now});
    return cut;
}

// The path from one point to another, when it is safe and not much longer than the straight line. `walk` ends
// `standOff` short of `to`. The straight line is asked first: it costs far less than a path search.
bool SafeWalk(Player* bot, Packs const& packs, Point const& from, Point const& to, float standOff,
              Movement::PointsArray& walk)
{
    float const straight = IdlePackRules::Dist(from, to);
    Point const end = straight > standOff ? IdlePackRules::Lerp(from, to, 1.0f - standOff / straight) : from;
    if (SafeLength(packs, {from, end}).cut)
        return false;

    PathGenerator path(bot);
    path.CalculatePath(from.x, from.y, from.z, to.x, to.y, to.z, false);
    int const broken = PATHFIND_INCOMPLETE | PATHFIND_NOPATH | PATHFIND_SHORTCUT | PATHFIND_NOT_USING_PATH |
                       PATHFIND_SHORT;
    if (!(path.GetPathType() & PATHFIND_NORMAL) || (path.GetPathType() & broken) || path.GetPath().size() < 2)
        return false;

    if (standOff > 0.0f)
        path.ShortenPathUntilDist(G3D::Vector3(to.x, to.y, to.z), standOff);

    walk = path.GetPath();
    std::vector<Point> const points = Points(walk);
    IdlePackRules::Cut const cut = SafeLength(packs, points);
    return !cut.cut && cut.total <= DETOUR_STRETCH * IdlePackRules::Dist(points.front(), points.back());
}

float WalkLength(Movement::PointsArray const& walk)
{
    float length = 0.0f;
    for (std::size_t i = 1; i < walk.size(); ++i)
        length += (walk[i] - walk[i - 1]).length();

    return length;
}

// The way round one side of the circle: its corners until the target can be reached, then the spot to reach it from.
// Empty when a corner cannot be walked to or the way is too long.
std::vector<Point> FindWay(Player* bot, Unit* target, float standOff, Packs const& packs,
                           IdlePackRules::Circle const& circle, bool clockwise, float& length)
{
    std::vector<Point> way;
    Point at = At(bot);
    length = 0.0f;
    for (Point corner : IdlePackRules::Ring(circle.center, circle.radius, at, clockwise))
    {
        corner.z = at.z;
        bot->UpdateAllowedPositionZ(corner.x, corner.y, corner.z);
        // A corner under his feet needs no walk, and a path search of no length would fail this side.
        if (IdlePackRules::Dist(at, corner) < IdlePackRules::MIN_WALK_YD)
            continue;

        Movement::PointsArray walk;
        if (!SafeWalk(bot, packs, at, corner, 0.0f, walk))
            break;

        length += WalkLength(walk);
        at = Points(walk).back();
        way.push_back(at);
        if (length > DETOUR_MAX_YD)
            break;

        if (SafeWalk(bot, packs, at, At(target), standOff, walk))
        {
            length += WalkLength(walk);
            way.push_back(Points(walk).back());
            return length <= DETOUR_MAX_YD ? way : std::vector<Point>();
        }
    }

    return {};
}

// Looks for the way round the pack that cuts the direct route, on the shorter side. A way that was started keeps its
// side for as long as that side works. False when a fresh reading shows the route free.
bool PlanDetour(PlayerbotAI* botAI, Unit* target, float standOff, IdlePacksState::Detour& detour)
{
    Player* bot = botAI->GetBot();
    Packs packs;
    Collect(botAI, bot, target, packs);
    IdlePackRules::Cut const cut = ReadRoute(bot, target, standOff, packs);
    if (!cut.cut)
        return false;

    IdlePackRules::Circle const circle = IdlePackRules::Around(packs.reaches, cut.pack);
    bool const keepSide = detour.started && !detour.way.empty();
    bool const side = detour.clockwise;
    std::vector<Point> best;
    float bestLength = DETOUR_MAX_YD;
    for (bool clockwise : {false, true})
    {
        if (keepSide && clockwise != side)
            continue;

        float length = 0.0f;
        std::vector<Point> way = FindWay(bot, target, standOff, packs, circle, clockwise, length);
        if (!way.empty() && length <= bestLength)
        {
            best = std::move(way);
            bestLength = length;
            detour.clockwise = clockwise;
        }
    }

    detour.way = std::move(best);
    return true;
}

// Only a tank looks for a way round, and only to a mob that hits a player who is no tank. Null when he needs none: the
// same, or a free route. Looked for once a second, and once in three while there is none.
IdlePacksState::Detour* ReadDetour(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    Unit* victim = target->GetVictim();
    if (!PlayerbotAI::IsTank(bot) || !victim || !victim->IsPlayer() || IsOnTank(bot, victim))
        return nullptr;

    IdlePacksState& state = State(botAI);
    uint32 const now = getMSTime();
    ObjectGuid const guid = target->GetGUID();
    std::erase_if(state.detours, [now](auto const& detour) { return now - detour.asked >= DETOUR_KEEP_MS; });
    auto const isTarget = [guid](auto const& detour) { return detour.target == guid; };

    float const standOff = ReachRange(botAI) + bot->GetCombatReach() + target->GetCombatReach();
    if (!IsRouteCut(botAI, bot, target, standOff))
    {
        std::erase_if(state.detours, isTarget);
        return nullptr;
    }

    auto found = std::find_if(state.detours.begin(), state.detours.end(), isTarget);
    if (found == state.detours.end())
    {
        found = state.detours.insert(found, IdlePacksState::Detour());
        found->target = guid;
    }

    found->asked = now;
    uint32 const wait = found->started || !found->way.empty() ? READ_MS : DETOUR_MISSED_MS;
    if (found->planned && now - found->planned < wait)
        return &*found;

    found->planned = now;
    if (!PlanDetour(botAI, target, standOff, *found))
    {
        state.detours.erase(found);
        return nullptr;
    }

    return &*found;
}

// The distance to the target at which the core's PetAI stops the pet.
float PetStandOff(Guardian* pet, Unit* target)
{
    if (std::find(std::begin(CASTER_PETS), std::end(CASTER_PETS), pet->GetEntry()) != std::end(CASTER_PETS))
        return PET_CAST_YD + pet->GetCombatReach() + target->GetCombatReach();

    return pet->GetMeleeRange(target);
}

// A mob that has the unit as its victim is in melee reach of it.
bool IsHit(Unit* unit)
{
    for (Unit* attacker : unit->getAttackers())
        if (attacker->GetVictim() == unit && attacker->IsWithinMeleeRange(unit))
            return true;

    return false;
}

// The pet would walk into an idle pack on its way to its victim, or else to the bot's target. An ordered target, "pet
// attack" and "pet stay" win, and so does a passive stance that the guard did not set.
bool MustHold(PlayerbotAI* botAI, Guardian* pet, IdlePacksState const& state)
{
    Unit* goal = pet->GetVictim();
    if (!goal)
        goal = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();

    if (!goal || !goal->IsAlive() || !InTrashFight(botAI, goal) || IdlePacks::IsOrdered(botAI, goal) ||
        (state.petCommanded && goal->GetGUID() == state.commandedVictim))
        return false;

    CharmInfo* charmInfo = pet->GetCharmInfo();
    if (!charmInfo || charmInfo->HasCommandState(COMMAND_STAY) ||
        (state.heldPets.empty() && pet->HasReactState(REACT_PASSIVE)) || IsHit(pet))
        return false;

    return IsRouteCut(botAI, pet, goal, PetStandOff(pet, goal));
}

// PetAI sends a released pet at the owner's next hit only, which with damage over time can be seconds away. A target the
// owner has no threat on is left alone: the bot may be holding its damage for the tank.
void ResumeAttack(PlayerbotAI* botAI, Guardian* pet)
{
    Player* bot = botAI->GetBot();
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (target && pet->AI() && !pet->GetVictim() && bot->IsValidAttackTarget(target) &&
        target->GetThreatMgr().GetThreat(bot) > 0.0f)
        pet->AI()->AttackStart(target);
}

// A held minion that is not passive was given a stance by a player or by "set pet stance": that one stays. So does a
// passive one: the order writes the player's stance too, the hold does not.
void ForgetChangedPets(Player* bot, std::vector<EncounterHelpers::SavedMinionStance>& held)
{
    if (held.empty())
        return;

    for (Unit* unit : bot->m_Controlled)
    {
        Creature* minion = unit->ToCreature();
        CharmInfo* charmInfo = minion ? minion->GetCharmInfo() : nullptr;
        if (!minion || (minion->HasReactState(REACT_PASSIVE) &&
                        (!charmInfo || charmInfo->GetPlayerReactState() != REACT_PASSIVE)))
            continue;

        uint32 const petNumber = minion->IsPet() && charmInfo ? charmInfo->GetPetNumber() : 0;
        std::erase_if(held, [&](EncounterHelpers::SavedMinionStance const& saved)
                      { return petNumber ? saved.petNumber == petNumber : saved.guid == minion->GetGUID(); });
    }
}

// Before a hold: the player's stance is set to the real one, so a later "pet passive" can be told from the hold.
void NoteStances(Player* bot)
{
    for (Unit* unit : bot->m_Controlled)
    {
        Creature* minion = unit->ToCreature();
        CharmInfo* charmInfo = minion ? minion->GetCharmInfo() : nullptr;
        if (charmInfo && !minion->HasReactState(REACT_PASSIVE))
            charmInfo->SetPlayerReactState(minion->GetReactState());
    }
}

// A mob that damage frees from a confuse, fear or stun is no alternative. A root is left out: the bot may hit it.
bool IsControlled(Unit* unit)
{
    return unit->HasBreakableByDamageAuraType(SPELL_AURA_MOD_CONFUSE) ||
           unit->HasBreakableByDamageAuraType(SPELL_AURA_MOD_FEAR) ||
           unit->HasBreakableByDamageAuraType(SPELL_AURA_MOD_STUN);
}

// The path up to the given length.
void CutPath(Movement::PointsArray& path, float length)
{
    float walked = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i)
    {
        G3D::Vector3 const leg = path[i] - path[i - 1];
        float const legLength = leg.length();
        if (walked + legLength >= length)
        {
            float const t = legLength > 0.0f ? (length - walked) / legLength : 0.0f;
            G3D::Vector3 const end = path[i - 1] + leg * t;
            path.resize(i);
            path.push_back(end);
            return;
        }

        walked += legLength;
    }
}
}  // namespace

bool IdlePacks::IsOrdered(PlayerbotAI* botAI, Unit* target)
{
    if (!target)
        return false;

    // Bots pick the skull before any other target, so it is an order as much as "attack" is.
    Group* group = botAI->GetBot()->GetGroup();
    if (group && group->GetTargetIcon(RtiTargetValue::skullIndex) == target->GetGUID())
        return true;

    GuidVector const& ordered = botAI->GetAiObjectContext()->GetValue<GuidVector>("prioritized targets")->RefGet();
    return std::find(ordered.begin(), ordered.end(), target->GetGUID()) != ordered.end();
}

// Asked in this order, the cheap tests first: a trash fight, an order, reach, the route, a taunt.
bool IdlePacks::IsBlocked(PlayerbotAI* botAI, Unit* target)
{
    if (!target || !InTrashFight(botAI, target) || IsOrdered(botAI, target) || InReach(botAI, target))
        return false;

    Player* bot = botAI->GetBot();
    float const standOff = ReachRange(botAI) + bot->GetCombatReach() + target->GetCombatReach();
    // A taunt is asked before the search for a way round, which costs far more.
    if (!IsRouteCut(botAI, bot, target, standOff) || CanTauntNow(botAI, target))
        return false;

    IdlePacksState::Detour const* detour = ReadDetour(botAI, target);
    return !detour || detour->way.empty();
}

Unit* IdlePacks::FirstFree(PlayerbotAI* botAI, GuidSet exclusions, std::function<Unit*(GuidSet const&)> const& choose)
{
    return IdlePackRules::FirstFree(
        std::move(exclusions), choose, [](Unit* unit) { return unit->GetGUID(); },
        [botAI](Unit* unit) { return IsBlocked(botAI, unit); }, IsControlled);
}

bool IdlePacks::IsStepSafe(PlayerbotAI* botAI, Unit* target, float x, float y, float z)
{
    if (!target || !InTrashFight(botAI, target))
        return true;

    Packs packs;
    Collect(botAI, botAI->GetBot(), target, packs);
    return !IsLineCut(botAI->GetBot(), packs, {x, y, z});
}

bool IdlePacks::CutToSafe(PlayerbotAI* botAI, Unit* target, Movement::PointsArray& path)
{
    if (path.size() < 2 || !InTrashFight(botAI, target))
        return true;

    Packs packs;
    Collect(botAI, botAI->GetBot(), target, packs);
    if (packs.reaches.empty())
        return true;

    IdlePackRules::Cut const cut = SafeLength(packs, Points(path));
    IdlePacksState& state = State(botAI);
    if (!cut.cut)
    {
        state.logged = ObjectGuid::Empty;
        return true;
    }

    CutPath(path, cut.safe);
    if (IdlePackRules::Walkable(cut))
    {
        state.logged = ObjectGuid::Empty;
        return true;
    }

    if (state.logged != target->GetGUID())
    {
        state.logged = target->GetGUID();
        LOG_DEBUG("playerbots", "idle pack: blocked {} from {} ({:.1f} of {:.1f} yd are safe)",
                  botAI->GetBot()->GetName(), target->GetName(), cut.safe, cut.total);
    }

    return false;
}

bool IdlePacks::NextDetourLeg(PlayerbotAI* botAI, Unit* target, Movement::PointsArray& leg)
{
    leg.clear();
    if (!target || !InTrashFight(botAI, target) || IsOrdered(botAI, target))
        return false;

    IdlePacksState::Detour* detour = ReadDetour(botAI, target);
    if (!detour)
        return false;

    Player* bot = botAI->GetBot();
    if (!detour->way.empty())
    {
        Packs packs;
        Collect(botAI, bot, target, packs);

        // The farthest point of the way that he can walk to from here.
        Point const at = At(bot);
        for (auto point = detour->way.rbegin(); point != detour->way.rend(); ++point)
        {
            // On a point of the way, what comes before it lies behind him.
            if (IdlePackRules::Dist(at, *point) < IdlePackRules::MIN_WALK_YD ||
                SafeWalk(bot, packs, at, *point, 0.0f, leg))
                break;

            leg.clear();
        }
    }

    // Without a leg a started way holds the tank: the direct route would take him back to the pack.
    if (leg.empty())
        return detour->started;

    if (!detour->started)
    {
        detour->started = true;
        LOG_DEBUG("playerbots", "idle pack: {} walks round to {}", bot->GetName(), target->GetName());
    }

    return true;
}

void IdlePacks::NoteLeg(PlayerbotAI* botAI, Unit* target, Movement::PointsArray const& leg)
{
    IdlePacksState& state = State(botAI);
    state.leg.clear();
    if (InTrashFight(botAI, target))
        state.leg = Points(leg);
}

bool IdlePacks::StopUnsafeLeg(PlayerbotAI* botAI, Unit* target)
{
    IdlePacksState& state = State(botAI);
    if (state.leg.empty())
        return false;

    // The leg is the bot's own while its end is still the last move and nothing of higher or equal rank replaced it.
    Player* bot = botAI->GetBot();
    LastMovement& last = botAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    Point const& end = state.leg.back();
    if (!bot->isMoving() || last.priority != MovementPriority::MOVEMENT_COMBAT ||
        last.lastMoveShort.GetExactDist2d(end.x, end.y) > LEG_END_YD)
    {
        state.leg.clear();
        return false;
    }

    if (!InTrashFight(botAI, target) ||
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE ||
        bot->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) != NULL_MOTION_TYPE)
        return false;

    Packs packs;
    Collect(botAI, bot, target, packs);
    if (packs.reaches.empty() ||
        IdlePackRules::LegStillSafe(state.leg, At(bot), packs.reaches,
                                    [&packs](std::size_t pack, Point const& at) { return packs.Sees(pack, at); }))
        return false;

    LOG_DEBUG("playerbots", "idle pack: stopped {} on a leg that a pack now cuts", bot->GetName());
    state.leg.clear();
    last.clear();
    bot->GetMotionMaster()->Clear(false);
    bot->StopMoving();
    return true;
}

bool IdlePacks::PullsOnLine(PlayerbotAI* botAI, Unit* target, std::string const& spell)
{
    IdlePacksState& state = State(botAI);
    Packs packs;
    if (InTrashFight(botAI, target))
        Collect(botAI, botAI->GetBot(), target, packs);

    bool const cut = IsLineCut(botAI->GetBot(), packs, At(target));
    if (!cut)
    {
        state.refused = ObjectGuid::Empty;
        return false;
    }

    // The line tells a refused charge from one that could not go off anyway; the raw guid ties it to one spawn.
    if (sLog->ShouldLog("playerbots", LogLevel::LOG_LEVEL_DEBUG) && state.refused != target->GetGUID() &&
        CouldCastNow(botAI, target, spell))
    {
        state.refused = target->GetGUID();
        LOG_DEBUG("playerbots", "idle pack: refused charge {} on {} ({})", botAI->GetBot()->GetName(),
                  target->GetName(), target->GetGUID().GetRawValue());
    }

    return true;
}

bool IdlePacks::IsLootBlocked(PlayerbotAI* botAI, WorldObject* object)
{
    if (!object || !Applies(botAI))
        return false;

    // Loot that the bot can open from where it stands needs no walk.
    Player* bot = botAI->GetBot();
    GameObject* go = object->ToGameObject();
    if (go ? go->IsAtInteractDistance(bot) : bot->IsWithinDistInMap(object, INTERACTION_DISTANCE))
        return false;

    return IsRouteCut(botAI, bot, object, sPlayerbotAIConfig.ContactDistance + object->GetCombatReach());
}

void IdlePacks::NotePetOrder(PlayerbotAI* botAI, Unit* target)
{
    IdlePacksState& state = State(botAI);
    state.petCommanded = true;
    state.commandedVictim = target->GetGUID();
}

void IdlePacks::GuardPet(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return;

    // Outside instances only a passive pet can be one that is still held.
    Map* map = bot->GetMap();
    if ((!map || !map->IsDungeon()) && !pet->HasReactState(REACT_PASSIVE))
        return;

    IdlePacksState& state = State(botAI);
    uint32 const now = getMSTime();
    if (state.petRead && now - state.petRead < PET_MS)
        return;

    state.petRead = now;
    ForgetChangedPets(bot, state.heldPets);

    CharmInfo* charmInfo = pet->GetCharmInfo();
    bool const commanded = charmInfo && charmInfo->IsCommandAttack();
    if (commanded && !state.petCommanded)
        state.commandedVictim = pet->GetVictim() ? pet->GetVictim()->GetGUID() : ObjectGuid::Empty;

    state.petCommanded = commanded;

    if (MustHold(botAI, pet, state))
    {
        if (pet->HasReactState(REACT_PASSIVE))
            return;

        NoteStances(bot);
        if (EncounterHelpers::SetMinionStancesForHold(bot, true, state.heldPets))
        {
            state.petCommanded = false;  // the recall clears the pet's flag
            LOG_DEBUG("playerbots", "idle pack: held the pet of {}", bot->GetName());
        }
    }
    else if (!state.heldPets.empty() && EncounterHelpers::SetMinionStancesForHold(bot, false, state.heldPets))
    {
        ResumeAttack(botAI, pet);
        LOG_DEBUG("playerbots", "idle pack: released the pet of {}", bot->GetName());
    }
}
