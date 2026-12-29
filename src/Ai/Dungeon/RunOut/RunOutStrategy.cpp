/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RunOutStrategy.h"
#include "Playerbots.h"
#include "RunOutMultipliers.h"

void VanillaDungeonRunOutStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Above critical heals, below "drop target".
    triggers.push_back(new TriggerNode("run out attack", {
        NextAction("run out of attack", ACTION_EMERGENCY + 6) }));
}

void VanillaDungeonRunOutStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new RunOutHoldMultiplier(botAI));
}
