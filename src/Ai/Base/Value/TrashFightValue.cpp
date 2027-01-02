/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TrashFightValue.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Map.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "ThreatManager.h"
#include "WaitForTankRules.h"
#include <algorithm>

bool TrashFightValue::IsBoss(Unit const* unit)
{
    Creature const* creature = unit ? unit->ToCreature() : nullptr;
    return creature && (creature->IsDungeonBoss() || creature->isWorldBoss());
}

static bool IsClearRunning(AiObjectContext* context)
{
    // mod-dungeon-clear owns this value. It is null while no clear runs, and an unknown name has no value.
    auto* partyTank = dynamic_cast<Value<Player*>*>(context->GetUntypedValue("dungeon clear party tank"));
    return partyTank && partyTank->Get();
}

TrashFight TrashFightValue::Calculate()
{
    TrashFight result = Read(botAI, sPlayerbotAIConfig.SightDistance);
    result.applies = result.applies && !IsBoss(AI_VALUE(Unit*, "current target"));
    return result;
}

TrashFight TrashFightValue::Read(PlayerbotAI* botAI, float memberRange)
{
    TrashFight result;
    Player* bot = botAI->GetBot();

    Map* map = bot->GetMap();
    if (!map || !map->IsDungeon())
        return result;

    Group* group = bot->GetGroup();
    if (!group)
        return result;

    float const sight = sPlayerbotAIConfig.SightDistance;
    std::string const& strategy = botAI->GetInstanceStrategy();
    bool boss = false;       // a boss is among the attackers ...
    bool ownTactic = false;  // ... and the map's strategy handles one of them

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != map ||
            (member != bot && bot->GetDistance2d(member) > memberRange))
            continue;

        if (member->IsInCombat())
            result.fight = true;

        for (auto const& [guid, threatRef] : member->GetThreatMgr().GetThreatenedByMeList())
        {
            Unit* attacker = threatRef->GetOwner();
            if (!attacker || !attacker->IsCreature() || !member->IsValidAttackTarget(attacker) ||
                member->GetDistance2d(attacker) >= sight)
                continue;

            result.fight = true;
            result.mobInCombat = true;
            if (IsBoss(attacker))
            {
                boss = true;
                ownTactic = ownTactic || WaitForTank::HasOwnTactic(strategy, attacker->GetEntry());
            }
            if (std::find(result.mobs.begin(), result.mobs.end(), guid) == result.mobs.end())
                result.mobs.push_back(guid);
        }
    }

    // The fight is read also while a clear runs, so a clear that stops mid-fight starts no new wait.
    bool const encounter = EncounterHelpers::IsEncounterInProgress(bot, bot->GetMapId());
    bool const clear = IsClearRunning(botAI->GetAiObjectContext());
    result.applies = !boss && !encounter && !clear;
    result.waits = !clear && !ownTactic && !(encounter && !boss && WaitForTank::HasOwnTactic(strategy, 0));
    return result;
}
