/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Naxx40Horsemen.h"

#include <algorithm>
#include <cmath>

#include "ChooseTargetActions.h"
#include "Config.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "HunterActions.h"
#include "InstanceScript.h"
#include "MovementActions.h"
#include "NaxxBossHelper.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WarriorActions.h"

namespace
{
enum Corners : uint8
{
    THANE,
    MOGRAINE,
    BLAUMEUX,
    ZELIEK
};

// mod-individual-progression's instance data ids (its naxxramas.h) and marks
constexpr uint32 DATA_MOGRAINE = 107, DATA_ZELIEK = 108, DATA_BLAUMEUX = 109, DATA_THANE = 110;
constexpr std::array<uint32, Naxx40Horsemen::CORNERS> DATA_HORSEMEN = {DATA_THANE, DATA_MOGRAINE, DATA_BLAUMEUX,
                                                                       DATA_ZELIEK};
constexpr std::array<uint32, Naxx40Horsemen::CORNERS> MARKS = {28832, 28834, 28833, 28835};
// The spirit that stays where a Horseman died and goes on casting his mark
constexpr std::array<uint32, Naxx40Horsemen::CORNERS> SPIRITS = {16778, 16775, 16776, 16777};

constexpr float ROOM_X = 2535.1f, ROOM_Y = -2968.7f;
constexpr float SPAWN_X = 2518.0f, SPAWN_Y = -2950.0f;
constexpr float FLOOR_Z = 241.3f;
// The middle of the room is a dais above the corners' floor. A ground lookup from the corners' height lands under it,
// where nothing is in sight, so lookups start above the dais.
constexpr float ABOVE_DAIS_Z = 247.0f;
// A mark lasts 25 seconds and comes every 12: the resting tank loses his only if the other holds through three.
constexpr uint32 SWAP_STACKS = 3;

bool IsTankBot(Player* player) { return PlayerbotAI::IsTank(player); }
bool IsHealerBot(Player* player) { return PlayerbotAI::IsHeal(player); }
bool IsRangedDpsBot(Player* player)
{
    return !PlayerbotAI::IsTank(player) && !PlayerbotAI::IsHeal(player) && PlayerbotAI::IsRanged(player);
}

// The form or stance the taunt needs, which a resting tank may have left.
char const* MissingTankForm(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() == CLASS_WARRIOR && !botAI->HasAura("defensive stance", bot))
        return "defensive stance";

    if (bot->getClass() == CLASS_DRUID && !botAI->HasAnyAuraOf(bot, "bear form", "dire bear form", nullptr))
        return botAI->CanCastSpell("dire bear form", bot) ? "dire bear form" : "bear form";

    return nullptr;
}

char const* TauntSpell(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return "taunt";
        case CLASS_PALADIN:
            return "hand of reckoning";
        case CLASS_DRUID:
            return "growl";
        case CLASS_DEATH_KNIGHT:
            return "dark command";
        default:
            return nullptr;
    }
}
}  // namespace

bool Naxx40Horsemen::Replaces(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || !IsNaxx40(bot))
        return false;

    uint32 tanks = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (Player* member = ref->GetSource())
            if (GET_PLAYERBOT_AI(member) && member->GetMap() == bot->GetMap() && IsTankBot(member) &&
                ++tanks == CORNERS)
                return true;

    return false;
}

bool Naxx40Horsemen::Update()
{
    uint32 const now = getMSTime();
    uint32 const idle = getMSTimeDiff(_searchedMs, now);
    if (idle < 200)
        return _active;

    // An action's helper only runs while its trigger holds, so a long pause means this is another pull.
    if (idle > 10000)
        _sinceMs = 0;

    _searchedMs = now;
    _active = false;
    for (ObjectGuid& boss : _bosses)
        boss.Clear();

    InstanceScript* instance = bot->GetInstanceScript();
    if (instance && IsNaxx40(bot) && bot->GetExactDist2d(ROOM_X, ROOM_Y) <= 150.0f && Replaces(bot))
    {
        for (uint8 corner = 0; corner < CORNERS; ++corner)
        {
            Creature* boss = instance->GetCreature(DATA_HORSEMEN[corner]);
            if (boss && boss->IsAlive() && boss->IsInCombat())
            {
                _bosses[corner] = boss->GetGUID();
                _active = true;
            }
        }
    }

    if (!_active)
    {
        for (ObjectGuid& spirit : _spirits)
            spirit.Clear();
    }
    else if (getMSTimeDiff(_spiritsSearchedMs, now) >= 1000)
    {
        _spiritsSearchedMs = now;
        for (uint8 corner = 0; corner < CORNERS; ++corner)
        {
            if (!_bosses[corner].IsEmpty() || !_spirits[corner].IsEmpty())
                continue;

            if (Creature* spirit = bot->FindNearestCreature(SPIRITS[corner], 200.0f))
                _spirits[corner] = spirit->GetGUID();
        }
    }

    if (!_active)
        _sinceMs = 0;
    else if (!_sinceMs)
    {
        _sinceMs = now;
        // IP's two damage tables: with the reduced one a mark stays survivable about twice as long.
        _retreatStacks = sConfigMgr->GetOption<bool>("IndividualProgression.doableNaxx40Bosses_4H", false) ? 8 : 4;
    }

    return _active;
}

Unit* Naxx40Horsemen::Boss(uint8 corner) const
{
    Unit* boss = botAI->GetUnit(_bosses[corner]);
    return boss && boss->IsAlive() ? boss : nullptr;
}

uint32 Naxx40Horsemen::Stacks(Unit* unit, uint8 corner) const
{
    Aura* mark = unit->GetAura(MARKS[corner]);
    return mark ? mark->GetStackAmount() : 0;
}

uint32 Naxx40Horsemen::MaxStacks(Unit* unit) const
{
    uint32 stacks = 0;
    for (uint8 corner = 0; corner < CORNERS; ++corner)
        stacks = std::max(stacks, Stacks(unit, corner));

    return stacks;
}

std::vector<Player*> Naxx40Horsemen::Members(bool (*role)(Player*)) const
{
    std::vector<Player*> members;
    Group* group = bot->GetGroup();
    if (!group)
        return members;

    // Member slots, so every bot numbers the others alike
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (member && member->GetMap() == bot->GetMap() && GET_PLAYERBOT_AI(member) && role(member))
            members.push_back(member);
    }

    return members;
}

std::array<std::vector<Player*>, Naxx40Horsemen::CORNERS> Naxx40Horsemen::Tanks() const
{
    std::array<std::vector<Player*>, CORNERS> corners;
    std::vector<Player*> spare;

    std::vector<Player*> const tanks = Members(IsTankBot);
    for (size_t i = 0; i < tanks.size(); ++i)
    {
        if (!tanks[i]->IsAlive())
            continue;

        if (i < 2 * CORNERS && Alive(i % CORNERS))
            corners[i % CORNERS].push_back(tanks[i]);
        else
            spare.push_back(tanks[i]);
    }

    // Every living Horseman gets one tank before any gets a relief; a corner without one borrows a relief. The tanks of
    // the dead ones become third tanks, who give the others longer to lose their marks.
    for (size_t wanted = 1; wanted <= 3; ++wanted)
    {
        for (uint8 corner = 0; corner < CORNERS; ++corner)
        {
            if (!Alive(corner) || corners[corner].size() >= wanted)
                continue;

            if (!spare.empty())
            {
                corners[corner].push_back(spare.front());
                spare.erase(spare.begin());
            }
            else if (wanted == 1)
            {
                for (std::vector<Player*>& other : corners)
                {
                    if (other.size() > 1)
                    {
                        corners[corner].push_back(other.back());
                        other.pop_back();
                        break;
                    }
                }
            }
        }
    }

    return corners;
}

// Every tank has to pick the same one: the most marked tank still below the swap count is the one holding. With all
// above it the Horseman's victim keeps him, as walking in again would only renew the other's marks, which last 25 s.
Player* Naxx40Horsemen::Holder(uint8 corner) const
{
    std::vector<Player*> const tanks = Tanks()[corner];
    Player* holder = nullptr;
    Player* least = nullptr;
    for (Player* tank : tanks)
    {
        uint32 const stacks = Stacks(tank, corner);
        if (stacks < SWAP_STACKS && (!holder || stacks > Stacks(holder, corner)))
            holder = tank;

        if (!least || stacks < Stacks(least, corner))
            least = tank;
    }

    if (holder)
        return holder;

    Unit* boss = Boss(corner);
    auto const current = std::find(tanks.begin(), tanks.end(), boss ? boss->GetVictim() : nullptr);
    return current != tanks.end() ? *current : least;
}

// A player tank gets one Horseman, that of the corner he is nearest to, until his marks reach the swap count.
Player* Naxx40Horsemen::PlayerTank(uint8 corner) const
{
    Unit* boss = Boss(corner);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    Player* player = victim ? victim->ToPlayer() : nullptr;
    if (!player || GET_PLAYERBOT_AI(player) || player->IsGameMaster() || !PlayerbotAI::IsTank(player, true) ||
        Stacks(player, corner) >= SWAP_STACKS)
        return nullptr;

    float const distance = player->GetExactDist2d(Corner(corner));
    for (uint8 other = 0; other < CORNERS; ++other)
        if (Boss(other) && player->GetExactDist2d(Corner(other)) < distance)
            return nullptr;

    return player;
}

int Naxx40Horsemen::TankCorner() const
{
    auto const corners = Tanks();
    for (uint8 corner = 0; corner < CORNERS; ++corner)
        if (std::find(corners[corner].begin(), corners[corner].end(), bot) != corners[corner].end())
            return corner;

    return -1;
}

int Naxx40Horsemen::HealerCorner(Player* healer) const
{
    // Mograine hits his tank hardest, so he gets the extra healer.
    constexpr std::array<uint8, CORNERS> order = {MOGRAINE, THANE, BLAUMEUX, ZELIEK};
    std::vector<uint8> living;
    for (uint8 corner : order)
        if (Alive(corner))
            living.push_back(corner);

    if (living.empty())
        return -1;

    // The dead keep their number, so their death moves nobody else.
    std::vector<Player*> const healers = Members(IsHealerBot);
    std::array<std::vector<Player*>, CORNERS> corners;
    for (size_t i = 0; i < healers.size(); ++i)
    {
        uint8 const own = order[i % CORNERS];
        if (healers[i]->IsAlive())
            corners[Alive(own) ? own : living[i % living.size()]].push_back(healers[i]);
    }

    // A corner whose healers are all dead takes one from the best staffed.
    for (uint8 corner : living)
    {
        auto const most = std::max_element(corners.begin(), corners.end(), [](auto const& a, auto const& b)
                                           { return a.size() < b.size(); });
        if (corners[corner].empty() && most->size() > 1)
        {
            corners[corner].push_back(most->back());
            most->pop_back();
        }
    }

    for (uint8 corner = 0; corner < CORNERS; ++corner)
        if (std::find(corners[corner].begin(), corners[corner].end(), healer) != corners[corner].end())
            return corner;

    return -1;
}

int Naxx40Horsemen::TargetCorner() const
{
    for (uint8 corner = 0; corner < CORNERS; ++corner)
        if (Boss(corner))
            return corner;

    return -1;
}

// Damage and melee-only taunts wait until the tank has brought the Horseman over, but not for ever.
bool Naxx40Horsemen::Placed(uint8 corner) const
{
    return getMSTimeDiff(_sinceMs, getMSTime()) > 15000 || Boss(corner)->GetExactDist2d(Corner(corner)) <= 10.0f;
}

int Naxx40Horsemen::AimCorner() const
{
    return PlayerbotAI::IsTank(bot) ? TankCorner() : TargetCorner();
}

Unit* Naxx40Horsemen::Prey() const
{
    int const corner = AimCorner();
    if (corner < 0)
        return nullptr;

    bool const may = PlayerbotAI::IsTank(bot) ? !PlayerTank(corner) && Holder(corner) == bot
                                              : Placed(corner) && !StaysOut();
    return may ? Boss(corner) : nullptr;
}

bool Naxx40Horsemen::StaysOut() const
{
    if (TargetCorner() != ZELIEK || PlayerbotAI::IsRanged(bot))
        return false;

    std::vector<Player*> const ranged = Members(IsRangedDpsBot);
    return std::any_of(ranged.begin(), ranged.end(), [](Player* member) { return member->IsAlive(); });
}

Position Naxx40Horsemen::Corner(uint8 corner)
{
    // The waypoints the core's Four Horsemen walk to
    static std::array<Position, CORNERS> const corners = {
        Position(2542.9f, -3015.0f, FLOOR_Z), Position(2583.9f, -2971.6f, FLOOR_Z),
        Position(2469.4f, -2947.6f, FLOOR_Z), Position(2517.8f, -2896.6f, FLOOR_Z)};
    return corners[corner];
}

// Out of reach of the marks cast from the corners
Position Naxx40Horsemen::Middle() { return Position(2521.0f, -2948.0f, FLOOR_Z); }

// A Horseman that died away from his corner leaves his spirit there, and its marks can reach the middle.
Position Naxx40Horsemen::Safe() const
{
    Position const middle = Middle();
    // Where marks are cast from: a spirit where it stands, a living Horseman in his corner.
    std::vector<std::pair<Position, float>> sources;
    bool spirits = false;
    for (uint8 corner = 0; corner < CORNERS; ++corner)
    {
        Unit* spirit = botAI->GetUnit(_spirits[corner]);
        if (!spirit && !Alive(corner))
            continue;

        float radius = 0.0f;
        if (SpellInfo const* mark = sSpellMgr->GetSpellInfo(MARKS[corner]))
            for (SpellEffectInfo const& effect : mark->Effects)
                if (effect.IsEffect())
                    radius = std::max(radius, effect.CalcRadius());

        sources.emplace_back(spirit ? spirit->GetPosition() : Corner(corner), radius > 0.0f ? radius : 55.0f);
        spirits = spirits || spirit;
    }

    if (!spirits)
        return middle;

    auto const clear = [&sources](Position const& pos)
    {
        float least = 100.0f;
        for (auto const& [from, radius] : sources)
            least = std::min(least, pos.GetExactDist2d(from) - radius);

        return least;
    };

    // The living Horsemen's marks leave only a few yards around the middle free, so stay as near to it as will do.
    constexpr float MARGIN = 3.0f;
    Position best = middle;
    float bestClear = clear(middle);
    for (float distance = 3.0f; distance <= 15.0f && bestClear < MARGIN; distance += 3.0f)
    {
        for (uint8 step = 0; step < 8; ++step)
        {
            float const angle = step * static_cast<float>(M_PI) / 4.0f;
            Position const spot(middle.GetPositionX() + distance * std::cos(angle),
                                middle.GetPositionY() + distance * std::sin(angle), FLOOR_Z);
            if (clear(spot) > bestClear)
            {
                best = spot;
                bestClear = clear(spot);
            }
        }
    }

    return best;
}

// Meteor splits among those close to Thane's tank and can come before he is in his corner, so his raid goes with him.
Position Naxx40Horsemen::Anchor(uint8 corner) const
{
    Unit* boss = corner == THANE ? Boss(corner) : nullptr;
    if (!boss || boss->GetExactDist2d(Corner(corner)) <= 10.0f)
        return Corner(corner);

    Player* holder = PlayerTank(corner);
    if (!holder)
        holder = Holder(corner);

    return holder ? holder->GetPosition() : Corner(corner);
}

Position Naxx40Horsemen::HealerPost(uint8 corner) const
{
    static std::array<Position, CORNERS> const posts = {
        Position(2537.5f, -3015.5f, FLOOR_Z), Position(2588.0f, -2968.0f, FLOOR_Z),
        Position(2469.4f, -2966.6f, FLOOR_Z), Position(2541.8f, -2896.6f, FLOOR_Z)};
    Position const tank = Corner(corner), anchor = Anchor(corner);
    return Position(anchor.GetPositionX() + posts[corner].GetPositionX() - tank.GetPositionX(),
                    anchor.GetPositionY() + posts[corner].GetPositionY() - tank.GetPositionY(), FLOOR_Z);
}

Position Naxx40Horsemen::DpsPost(uint8 corner) const
{
    Position const tank = Corner(corner);
    if (corner == THANE || corner == MOGRAINE)
    {
        // Behind the tank: close enough to share Meteor, far enough from the boss to shoot him
        float const angle = std::atan2(tank.GetPositionY() - SPAWN_Y, tank.GetPositionX() - SPAWN_X);
        Position const anchor = Anchor(corner);
        return Position(anchor.GetPositionX() + 4.0f * std::cos(angle), anchor.GetPositionY() + 4.0f * std::sin(angle),
                        FLOOR_Z);
    }

    if (!PlayerbotAI::IsRanged(bot))
        return tank;

    // Two arcs on the room side. Holy Wrath jumps more than 10 yards, so no place is near the tank, or he would hand
    // it on to everyone standing together.
    static std::array<std::pair<float, float>, 11> const places = {
        {{26, 0}, {26, 26}, {26, -26}, {26, 52}, {26, -52}, {26, 78}, {26, -78}, {33, 13}, {33, -13}, {33, 39},
         {33, -39}}};

    std::vector<Player*> const ranged = Members(IsRangedDpsBot);
    size_t const index = std::find(ranged.begin(), ranged.end(), bot) - ranged.begin();
    auto const [distance, degrees] = places[index % places.size()];

    Position const safe = Middle();
    float const angle =
        std::atan2(safe.GetPositionY() - tank.GetPositionY(), safe.GetPositionX() - tank.GetPositionX()) +
        degrees * static_cast<float>(M_PI) / 180.0f;
    return Position(tank.GetPositionX() + distance * std::cos(angle), tank.GetPositionY() + distance * std::sin(angle),
                    FLOOR_Z);
}

template <typename Base>
bool Naxx40HorsemenWalk<Base>::Go(Position const& pos)
{
    if (this->bot->GetExactDist2d(pos) <= 2.0f)
        return false;

    float x = pos.GetPositionX(), y = pos.GetPositionY(), z = ABOVE_DAIS_Z;
    this->bot->UpdateAllowedPositionZ(x, y, z);
    return this->MoveTo(this->bot->GetMapId(), x, y, z, false, false, false, false,
                        MovementPriority::MOVEMENT_COMBAT);
}

bool Naxx40HorsemenTankAction::Execute(Event /*event*/)
{
    if (!PlayerbotAI::IsTank(bot) || !_helper.Update())
        return false;

    int const corner = _helper.TankCorner();
    Unit* boss = corner < 0 ? nullptr : _helper.Boss(corner);
    if (!boss)
        return Go(_helper.Safe());

    if (_helper.PlayerTank(corner))
        return Go(_helper.Safe());

    Unit* victim = boss->GetVictim();
    if (_helper.Holder(corner) == bot)
        return victim == bot ? Engage(boss) : Taunt(boss);

    // The old holder keeps the Horseman in the corner until the next one has taken it. The marks halve the threat of
    // those near only, so it can come back to him on his way out; he brings it back and the holder taunts again.
    return victim == bot ? ToCorner(corner) : Go(_helper.Safe());
}

bool Naxx40HorsemenTankAction::Engage(Unit* boss)
{
    bool const attacked = AI_VALUE(Unit*, "current target") != boss && Attack(boss);
    return ToCorner(_helper.TankCorner()) || attacked;
}

bool Naxx40HorsemenTankAction::ToCorner(uint8 corner)
{
    Position const pos = Naxx40Horsemen::Corner(corner);
    if (bot->GetExactDist2d(pos) <= 3.0f)
        return false;

    return MoveTo(bot->GetMapId(), pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), false, false, false,
                  false, MovementPriority::MOVEMENT_COMBAT);
}

bool Naxx40HorsemenTankAction::Taunt(Unit* boss)
{
    char const* form = MissingTankForm(botAI, bot);
    if (form && botAI->CanCastSpell(form, bot) && botAI->CastSpell(form, bot))
        return true;

    char const* spell = TauntSpell(bot);
    // In a swap only from melee: a taunt from range drags the Horseman out of his corner after a tank with no other
    // threat on him. Not so at the pull, where he is in no corner yet and that tank would walk off with him.
    Player* victim = boss->GetVictim() ? boss->GetVictim()->ToPlayer() : nullptr;
    bool const tanked = victim && PlayerbotAI::IsTank(victim);
    bool const swap = tanked && _helper.Placed(_helper.TankCorner());
    bool const los = bot->IsWithinLOSInMap(boss);
    bool const melee = bot->GetExactDist2d(boss) <= 8.0f;
    bool const near = los && (swap ? melee : bot->IsWithinDistInMap(boss, 28.0f));
    if (near && spell && botAI->CanCastSpell(spell, boss) && botAI->CastSpell(spell, boss))
    {
        Attack(boss);
        return true;
    }

    // The taunt is resisted or still cooling down, and every mark the old holder takes meanwhile stays 25 seconds.
    if (los && melee && tanked && BackupTaunt(boss, victim))
    {
        Attack(boss);
        return true;
    }

    if (bot->GetExactDist2d(boss) > 5.0f)
        return MoveTo(bot->GetMapId(), boss->GetPositionX(), boss->GetPositionY(), boss->GetPositionZ(), false, false,
                      false, false, MovementPriority::MOVEMENT_COMBAT);

    return AI_VALUE(Unit*, "current target") != boss && Attack(boss);
}

bool Naxx40HorsemenTankAction::BackupTaunt(Unit* boss, Player* holder)
{
    // A taunt on several targets would take a second Horseman standing close, as all four do at the pull.
    bool alone = true;
    for (uint8 corner = 0; corner < Naxx40Horsemen::CORNERS; ++corner)
    {
        Unit* other = _helper.Boss(corner);
        if (other && other != boss && boss->GetExactDist2d(other) <= 20.0f)
            alone = false;
    }

    auto const cast = [this](char const* spell, Unit* target)
    { return botAI->CanCastSpell(spell, target) && botAI->CastSpell(spell, target); };

    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return cast("mocking blow", boss) || (alone && cast("challenging shout", boss));
        case CLASS_PALADIN:
            return alone && cast("righteous defense", holder);
        case CLASS_DRUID:
            return alone && cast("challenging roar", boss);
        case CLASS_DEATH_KNIGHT:
            return cast("death grip", boss);
        default:
            return false;
    }
}

bool Naxx40HorsemenTargetAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsHeal(bot) || !_helper.Update())
    {
        // The fight is over: give the pets their stance back.
        bool const restored = EncounterHelpers::SetMinionStancesForHold(bot, false, _petStances);
        _petStances.clear();
        return restored;
    }

    Unit* prey = _helper.Prey();
    bool changed = EncounterHelpers::SetMinionStancesForHold(bot, !prey, _petStances);
    if (prey)
    {
        // A target selected while held has no swing yet.
        bool const engaged = AI_VALUE(Unit*, "current target") == prey &&
                             (PlayerbotAI::IsRanged(bot) || bot->GetVictim() == prey);
        return (!engaged && Attack(prey)) || changed;
    }

    // Swings and shots go on by themselves, and a target picked before the fight would be attacked through it.
    changed |= EncounterHelpers::StopAttackingAndChanneling(bot);
    int const corner = _helper.AimCorner();
    if (corner >= 0)
        changed |= EncounterHelpers::SelectTarget(botAI, _helper.Boss(corner));

    return changed;
}

bool Naxx40HorsemenTrigger::IsActive()
{
    if (_helper.Update())
        return true;

    auto* target = static_cast<Naxx40HorsemenTargetAction*>(context->GetAction("naxx40 horsemen target"));
    return target && target->HoldsPets();
}

bool Naxx40HorsemenPositionAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsTank(bot) || !_helper.Update())
        return false;

    uint32 const retreat = _helper.RetreatStacks();
    if (PlayerbotAI::IsHeal(bot))
    {
        int const corner = _helper.HealerCorner(bot);
        if (corner < 0)
            return Go(_helper.Safe());

        // A healer only leaves while another one stays with the tank.
        if (_helper.MaxStacks(bot) >= retreat)
        {
            Group* group = bot->GetGroup();
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* other = ref->GetSource();
                if (other && other != bot && other->IsAlive() && PlayerbotAI::IsHeal(other) &&
                    _helper.HealerCorner(other) == corner && _helper.MaxStacks(other) < retreat)
                    return Go(_helper.Safe());
            }
        }

        return Go(_helper.HealerPost(corner));
    }

    int const corner = _helper.TargetCorner();
    if (corner < 0 || _helper.MaxStacks(bot) >= retreat || _helper.StaysOut())
        return Go(_helper.Safe());

    // Melee follow the boss once it is in its corner.
    if (PlayerbotAI::IsRanged(bot) || !_helper.Placed(corner))
        return Go(_helper.DpsPost(corner));

    return false;
}

float Naxx40HorsemenMultiplier::GetValue(Action* action)
{
    if (!_helper.Update())
        return 1.0f;

    // Taunts belong to the tank action. A Horseman also leaves its corner when another tank's area attack takes it at
    // the pull, where all four stand together, or when threat is handed to another tank.
    if (EncounterHelpers::IsTauntAction(bot, action) || EncounterHelpers::IsAoeThreatAction(bot, action) ||
        dynamic_cast<CastTauntOnSnareTargetAction*>(action) ||
        dynamic_cast<CastMisdirectionOnMainTankAction*>(action) ||
        dynamic_cast<CastTricksOfTheTradeOnMainTankAction*>(action))
        return 0.0f;

    if (dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
        dynamic_cast<FollowAction*>(action) || dynamic_cast<FleeAction*>(action) ||
        dynamic_cast<CastReachTargetSpellAction*>(action))
        return 0.0f;

    if (dynamic_cast<CombatFormationMoveAction*>(action) && !dynamic_cast<SetBehindTargetAction*>(action))
        return 0.0f;

    if (PlayerbotAI::IsHeal(bot))
    {
        if (!dynamic_cast<ReachPartyMemberToHealAction*>(action))
            return 1.0f;

        // Walking to a patient in another corner would leave this corner's tank without a healer.
        Unit* patient = action->GetTarget();
        int const corner = _helper.HealerCorner(bot);
        return patient && corner >= 0 && _helper.HealerPost(corner).GetExactDist2d(patient) > 35.0f ? 0.0f : 1.0f;
    }

    if (dynamic_cast<ReachTargetAction*>(action))
        return PlayerbotAI::IsTank(bot) || PlayerbotAI::IsRanged(bot) || !_helper.Prey() ? 0.0f : 1.0f;

    bool const own = dynamic_cast<Naxx40HorsemenTankAction*>(action) ||
                     dynamic_cast<Naxx40HorsemenTargetAction*>(action);
    bool const attacks = action->getName() == "pet attack" ||
                         (EncounterHelpers::IsDpsHoldCandidate(bot, action) &&
                          !dynamic_cast<CastHealingSpellAction*>(action));
    if (!own && attacks && !_helper.Prey())
        return EncounterHelpers::GetDpsHoldValue(bot, action);

    return 1.0f;
}
