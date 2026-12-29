/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BRSStrategy.h"
#include "BRSHelpers.h"
#include "BRSMultipliers.h"
#include "Playerbots.h"

void VanillaDungeonBlackrockSpireStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Above "tank assist" (50), so the taking tank is not turned to a guard.
    triggers.push_back(new TriggerNode("drakkisath tank swap", {
        NextAction("drakkisath hold", ACTION_RAID) }));
}

void VanillaDungeonBlackrockSpireStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new BlackrockSpireDrakkisathTauntMultiplier(botAI));
}

void VanillaDungeonBlackrockSpireStrategy::AppendTargetExclusions(GuidSet& exclusions, TargetValueExclusionType type)
{
    if (type != TargetValueExclusionType::TankTarget)
        return;

    Unit* boss = BlackrockSpireHelpers::GetDrakkisathToHold(botAI);
    if (!boss)
        return;

    AiObjectContext* context = botAI->GetAiObjectContext();
    for (ObjectGuid guid : AI_VALUE_REF(GuidVector, "attackers"))
    {
        if (guid != boss->GetGUID())
            exclusions.insert(guid);
    }
}
