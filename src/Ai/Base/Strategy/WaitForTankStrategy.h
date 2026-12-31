/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_WAITFORTANKSTRATEGY_H
#define PLAYERBOTS_WAITFORTANKSTRATEGY_H

#include "Multiplier.h"
#include "ObjectGuid.h"
#include "Strategy.h"
#include "Value.h"
#include "WaitForTankRules.h"

class PlayerbotAI;
class Unit;

// In a trash fight in an instance, damage waits until a tank has the pack. The rules are in WaitForTankRules.h.
class WaitForTankStrategy : public Strategy
{
public:
    WaitForTankStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    std::string const getName() override { return "wait for tank"; }

    // False for a tank and for a bot whose combat engine lacks the strategy.
    static bool ShouldWait(PlayerbotAI* botAI);
    // True while the bot waits and the approach to a mob is held too: before the fight, or while a tank runs.
    static bool HoldsApproach(PlayerbotAI* botAI);

private:
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};

class WaitForTankMultiplier : public Multiplier
{
public:
    WaitForTankMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "wait for tank") {}

    float GetValue(Action* action) override;
};

// True while the bot waits. The fight's clock is the group's; this holds what is the bot's own.
class WaitForTankValue : public CalculatedValue<bool>
{
public:
    WaitForTankValue(PlayerbotAI* botAI) : CalculatedValue<bool>(botAI, "wait for tank") {}

    bool Calculate() override;

    bool HoldsApproach() const { return _waiting && (_beforeFight || _tankRunning); }

private:
    bool Evaluate(Unit* target);
    bool Step(WaitForTank::Fight const& fight, WaitForTank::Facts const& facts, uint32 now);

    WaitForTank::Clock _clock;
    bool _logged = false;
    bool _waiting = false;
    bool _beforeFight = false;
    bool _tankRunning = false;
    bool _evaluated = false;
    uint32 _tick = 0;     // the world tick of the last answer ...
    ObjectGuid _target;   // ... and the target it was for
};

#endif
