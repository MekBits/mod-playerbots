/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IdlePacks.h"

#include <algorithm>

#include "Creature.h"
#include "GridNotifiers.h"
#include "IdlePackRules.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "MotionMaster.h"
#include "PathGenerator.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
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
char const* const TAUNT_SPELLS[] = {"taunt", "growl", "hand of reckoning", "dark command"};

IdlePacksState& State(PlayerbotAI* botAI)
{
    return botAI->GetAiObjectContext()->GetValue<IdlePacksState>("idle packs")->RefGet();
}

Point At(WorldObject const* object) { return {object->GetPositionX(), object->GetPositionY(), object->GetPositionZ()}; }

// A trash fight in an instance: the only place where the pack check runs. A target already in combat is a fight
// too: the view is up to 250 ms old and can say "no fight" on the first tick after the pull.
bool InTrashFight(PlayerbotAI* botAI, Unit* target = nullptr)
{
    Map* map = botAI->GetBot()->GetMap();
    if (!map || !map->IsDungeon())
        return false;

    TrashFight const& view = botAI->GetAiObjectContext()->GetValue<TrashFight>("trash fight")->RefGet();
    return view.applies && (view.fight || (target && target->IsInCombat()));
}

// A creature that attacks a bot that comes within its range, as the core's proximity aggro has it. The bot's stealth
// is ignored: a rogue that stealths mid-approach must not make the pack vanish from the check.
bool IsIdle(Player* bot, Creature* creature)
{
    return creature->IsAlive() && !creature->IsEngaged() && !creature->IsInEvadeMode() &&
           creature->HasReactState(REACT_AGGRESSIVE) && !creature->IsCivilian() && !creature->IsImmuneToPC() &&
           creature->IsHostileTo(bot) && !creature->IsNeutralToAll() && creature->CanSeeOrDetect(bot, true);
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
// that could attack the bot where it stands is left out, so nobody is trapped by it, and so is one the fight calls in.
void Collect(PlayerbotAI* botAI, Unit* target, Packs& packs)
{
    Player* bot = botAI->GetBot();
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
    fight.push_back(target->GetGUID());

    Point const botAt = At(bot);
    for (ObjectGuid const& guid : state.creatures)
    {
        Unit* unit = botAI->GetUnit(guid);
        Creature* creature = unit ? unit->ToCreature() : nullptr;
        if (!creature || !IsIdle(bot, creature) || IsCalledIn(botAI, creature, fight))
            continue;

        IdlePackRules::Reach reach;
        reach.center = At(creature);
        reach.range = creature->GetAggroRange(bot) + creature->m_CombatDistance;
        reach.height = CREATURE_Z_ATTACK_RANGE + creature->m_CombatDistance;
        reach.sizes = creature->GetObjectSize() + bot->GetObjectSize();
        reach.flies = creature->CanFly();
        if (reach.range <= 0.0f)
            continue;

        float const offset = bot->GetCollisionHeight() - creature->GetCollisionHeight();
        if (IdlePackRules::Inside(reach, botAt,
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

// A tank turns to a mob he can taunt now: it is on a non-tank, within 30 yd, and a taunt is ready. CanCastSpell is
// true out of range, so the distance is asked apart.
bool CanTauntNow(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (!PlayerbotAI::IsTank(bot) || bot->GetExactDist(target) > TAUNT_YD)
        return false;

    Unit* victim = target->GetVictim();
    Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
    if (!victim || victim == bot ||
        (victimPlayer && WaitForTank::IsTankMember(victimPlayer, PlayerbotAI::GetMainTankGuid(bot->GetGroup()))))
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

// The route to the target, as ReachCombatTo walks it but the whole way, is cut by an idle pack. No path is not cut.
bool ReadRoute(PlayerbotAI* botAI, Unit* target, Packs const& packs)
{
    Player* bot = botAI->GetBot();

    PathGenerator path(bot);
    path.CalculatePath(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), false);
    int const usable = PATHFIND_NORMAL | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT;
    if (!(path.GetPathType() & usable) || path.GetPath().size() < 2)
        return false;

    float const standOff = ReachRange(botAI) + bot->GetCombatReach() + target->GetCombatReach();
    path.ShortenPathUntilDist(G3D::Vector3(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()),
                              standOff);

    std::vector<Point> route;
    for (G3D::Vector3 const& point : path.GetPath())
        route.push_back({point.x, point.y, point.z});

    return SafeLength(packs, route).cut;
}

bool IsRouteCut(PlayerbotAI* botAI, Unit* target)
{
    // The cached read goes first, so a blocked mob rebuilds the idle list once a second and not on every tick.
    IdlePacksState& state = State(botAI);
    uint32 const now = getMSTime();
    ObjectGuid const guid = target->GetGUID();
    std::erase_if(state.paths, [now](auto const& read) { return now - read.read >= PATH_STALE_MS; });
    for (IdlePacksState::PathRead const& read : state.paths)
        if (read.target == guid && now - read.read < READ_MS)
            return read.cut;

    Packs packs;
    Collect(botAI, target, packs);

    // A path is searched only when a pack could cut it: its range comes within twice the distance to the target.
    Point const botAt = At(botAI->GetBot());
    float const distance = botAI->GetBot()->GetExactDist(target);
    if (!std::any_of(packs.reaches.begin(), packs.reaches.end(),
                     [&](IdlePackRules::Reach const& reach) { return IdlePackRules::Near(reach, botAt, distance); }))
        return false;

    bool const cut = ReadRoute(botAI, target, packs);
    std::erase_if(state.paths, [guid](auto const& read) { return read.target == guid; });
    state.paths.push_back({guid, cut, now});
    return cut;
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

    GuidVector const& ordered = botAI->GetAiObjectContext()->GetValue<GuidVector>("prioritized targets")->RefGet();
    return std::find(ordered.begin(), ordered.end(), target->GetGUID()) != ordered.end();
}

// Asked in this order, the cheap tests first: a trash fight, an order, reach, the route, a taunt.
bool IdlePacks::IsBlocked(PlayerbotAI* botAI, Unit* target)
{
    if (!target || !InTrashFight(botAI, target) || IsOrdered(botAI, target) || InReach(botAI, target))
        return false;

    return IsRouteCut(botAI, target) && !CanTauntNow(botAI, target);
}

Unit* IdlePacks::FirstFree(PlayerbotAI* botAI, GuidSet exclusions, std::function<Unit*(GuidSet const&)> const& choose)
{
    return IdlePackRules::FirstFree(
        std::move(exclusions), choose, [](Unit* unit) { return unit->GetGUID(); },
        [botAI](Unit* unit) { return IsBlocked(botAI, unit); }, IsControlled);
}

bool IdlePacks::CutToSafe(PlayerbotAI* botAI, Unit* target, Movement::PointsArray& path)
{
    if (path.size() < 2 || !InTrashFight(botAI, target))
        return true;

    Packs packs;
    Collect(botAI, target, packs);
    if (packs.reaches.empty())
        return true;

    std::vector<Point> route;
    for (G3D::Vector3 const& point : path)
        route.push_back({point.x, point.y, point.z});

    IdlePackRules::Cut const cut = SafeLength(packs, route);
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

void IdlePacks::NoteLeg(PlayerbotAI* botAI, Unit* target, Movement::PointsArray const& leg)
{
    IdlePacksState& state = State(botAI);
    state.leg.clear();
    if (!InTrashFight(botAI, target))
        return;

    for (G3D::Vector3 const& point : leg)
        state.leg.push_back({point.x, point.y, point.z});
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
    Collect(botAI, target, packs);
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
        Collect(botAI, target, packs);

    bool const cut = !packs.reaches.empty() && SafeLength(packs, {At(botAI->GetBot()), At(target)}).cut;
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
