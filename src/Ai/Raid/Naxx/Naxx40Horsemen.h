/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXX40HORSEMEN_H
#define PLAYERBOTS_NAXX40HORSEMEN_H

#include <array>
#include <vector>

#include "AiObject.h"
#include "AttackAction.h"
#include "EncounterHelpers.h"
#include "MovementActions.h"
#include "Multiplier.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "Trigger.h"

// Naxxramas 40's Four Horsemen: one tank in each corner with a relief that takes over before the mark stacks up,
// healers split over the corners and the damage dealers killing one Horseman at a time.
// The corners are numbered in kill order: Thane, Mograine, Blaumeux, Zeliek.
class Naxx40Horsemen : public AiObject
{
public:
    static constexpr uint8 CORNERS = 4;

    explicit Naxx40Horsemen(PlayerbotAI* botAI) : AiObject(botAI) {}

    // Naxx40 with a tank bot for every corner. Without them the WotLK handling stays.
    static bool Replaces(Player* bot);

    bool Update();
    Unit* Boss(uint8 corner) const;
    bool Alive(uint8 corner) const { return !_bosses[corner].IsEmpty(); }

    uint32 Stacks(Unit* unit, uint8 corner) const;
    uint32 MaxStacks(Unit* unit) const;
    uint32 RetreatStacks() const { return _retreatStacks; }

    // Living tanks of each corner, the one that pulls first.
    std::array<std::vector<Player*>, CORNERS> Tanks() const;
    // The corner tank that is to hold its Horseman now.
    Player* Holder(uint8 corner) const;
    // The player tank who has this Horseman and keeps it, null when a bot tank is to take it.
    Player* PlayerTank(uint8 corner) const;
    // -1 for none.
    int TankCorner() const;
    int HealerCorner(Player* healer) const;
    int TargetCorner() const;
    // The Horseman is in its corner, or the pull is long over.
    bool Placed(uint8 corner) const;
    // The corner whose Horseman this bot is to attack, or waits to attack. -1 for none.
    int AimCorner() const;
    // The Horseman a tank or damage dealer may harm now. Null holds him: not this tank's to hold, or for a damage
    // dealer not placed yet, or one melee stay out of.
    Unit* Prey() const;
    // Holy Wrath jumps from Zeliek's tank through everyone standing close, so only ranged kill him.
    bool StaysOut() const;

    static Position Corner(uint8 corner);
    static Position Middle();
    // Where those who wait stand: the middle, or near it when a spirit's marks reach there.
    Position Safe() const;
    // Where the raid of a corner gathers.
    Position Anchor(uint8 corner) const;
    Position HealerPost(uint8 corner) const;
    Position DpsPost(uint8 corner) const;

private:
    std::vector<Player*> Members(bool (*role)(Player*)) const;

    std::array<ObjectGuid, CORNERS> _bosses;
    std::array<ObjectGuid, CORNERS> _spirits;
    uint32 _spiritsSearchedMs = 0;
    uint32 _searchedMs = 0;
    uint32 _sinceMs = 0;
    uint32 _retreatStacks = 4;
    bool _active = false;
};

class Naxx40HorsemenTrigger : public Trigger
{
public:
    explicit Naxx40HorsemenTrigger(PlayerbotAI* botAI) : Trigger(botAI, "naxx40 horsemen"), _helper(botAI) {}
    bool IsActive() override;

private:
    Naxx40Horsemen _helper;
};

// Walks to a spot on the room's floor or dais. False once there.
template <typename Base>
class Naxx40HorsemenWalk : public Base
{
protected:
    using Base::Base;
    bool Go(Position const& pos);
};

class Naxx40HorsemenTankAction : public Naxx40HorsemenWalk<AttackAction>
{
public:
    explicit Naxx40HorsemenTankAction(PlayerbotAI* botAI)
        : Naxx40HorsemenWalk(botAI, "naxx40 horsemen tank"), _helper(botAI)
    {
    }
    bool Execute(Event event) override;

private:
    bool Taunt(Unit* boss);
    bool BackupTaunt(Unit* boss, Player* holder);
    bool Engage(Unit* boss);
    bool ToCorner(uint8 corner);

    Naxx40Horsemen _helper;
};

// Keeps a tank or damage dealer and his pets off every Horseman but the one he may harm.
class Naxx40HorsemenTargetAction : public AttackAction
{
public:
    explicit Naxx40HorsemenTargetAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "naxx40 horsemen target"), _helper(botAI)
    {
    }
    bool Execute(Event event) override;
    // A pet this action set passive and has not given its stance back.
    bool HoldsPets() const { return !_petStances.empty(); }

private:
    Naxx40Horsemen _helper;
    std::vector<EncounterHelpers::SavedMinionStance> _petStances;
};

class Naxx40HorsemenPositionAction : public Naxx40HorsemenWalk<MovementAction>
{
public:
    explicit Naxx40HorsemenPositionAction(PlayerbotAI* botAI)
        : Naxx40HorsemenWalk(botAI, "naxx40 horsemen position"), _helper(botAI)
    {
    }
    bool Execute(Event event) override;

private:
    Naxx40Horsemen _helper;
};

class Naxx40HorsemenMultiplier : public Multiplier
{
public:
    explicit Naxx40HorsemenMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "naxx40 horsemen"), _helper(botAI) {}
    float GetValue(Action* action) override;

private:
    Naxx40Horsemen _helper;
};

#endif
