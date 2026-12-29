/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZGStrategy.h"
#include "Playerbots.h"
#include "ZGHelpers.h"
#include "ZGMultipliers.h"

using namespace ZulGurubHelpers;

void RaidZulGurubStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // High Priest Thekal
    triggers.push_back(new TriggerNode("high priest thekal held member",
        { NextAction("high priest thekal stop attacking held member", ACTION_RAID + 2) }));

    // Bloodlord Mandokir
    triggers.push_back(new TriggerNode("bloodlord mandokir threatening gaze",
        { NextAction("bloodlord mandokir stop causing threat", ACTION_EMERGENCY + 6) }));

    // High Priest Venoxis
    triggers.push_back(new TriggerNode("high priest venoxis holy wrath",
        { NextAction("high priest venoxis avoid holy wrath", ACTION_RAID + 1) }));

    // Jin'do the Hexxer
    triggers.push_back(new TriggerNode("jin'do the hexxer totem or ward",
        { NextAction("jin'do the hexxer mark totem or ward", ACTION_RAID + 1) }));
}

void RaidZulGurubStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new HakkarKeepPoisonousBloodMultiplier(botAI));
    multipliers.push_back(new HighPriestThekalHoldTrioMultiplier(botAI));
    multipliers.push_back(new HighPriestVenoxisKeepRangedOutOfMeleeMultiplier(botAI));
    multipliers.push_back(new JindoTheHexxerKeepDelusionsMultiplier(botAI));
    multipliers.push_back(new BloodlordMandokirCauseNoThreatUnderGazeMultiplier(botAI));
}

void RaidZulGurubStrategy::AppendTargetExclusions(GuidSet& exclusions, TargetValueExclusionType type)
{
    if (type != TargetValueExclusionType::DpsTarget && type != TargetValueExclusionType::DebuffTarget)
        return;

    for (Unit* member : GetThekalTrio(botAI->GetBot()).held)
        exclusions.insert(member->GetGUID());
}
