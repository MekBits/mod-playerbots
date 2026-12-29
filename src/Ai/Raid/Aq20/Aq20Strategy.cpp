/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq20Strategy.h"
#include "Aq20Multipliers.h"
#include "Strategy.h"

void RaidAq20Strategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("aq20 move to crystal",
            { NextAction("aq20 use crystal", ACTION_RAID) }));

    triggers.push_back(
        new TriggerNode("ossirian pet stance",
            { NextAction("ossirian set pet stance", ACTION_RAID + 1) }));

    // Above the walk, which takes every tick.
    triggers.push_back(
        new TriggerNode("ossirian attack hold",
            { NextAction("ossirian hold attack", ACTION_RAID + 2) }));

    triggers.push_back(
        new TriggerNode("kurinnaxx sand trap",
            { NextAction("kurinnaxx leave sand trap", ACTION_RAID + 1) }));

    // No vanilla source shields here: the tactic is to drain his mana, which the bots cannot do fast enough.
    triggers.push_back(
        new TriggerNode("moam arcane eruption",
            { NextAction("moam shield", ACTION_RAID) }));

    triggers.push_back(
        new TriggerNode("ayamiss larva",
            { NextAction("ayamiss kill larva", ACTION_RAID) }));
}

void RaidAq20Strategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new AyamissKeepLarvaMultiplier(botAI));
    multipliers.push_back(new OssirianHoldAtCrystalMultiplier(botAI));
}
