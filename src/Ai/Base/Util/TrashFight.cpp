/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TrashFight.h"

#include <algorithm>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Map.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "ThreatManager.h"
#include "WaitForTankRules.h"

namespace
{
bool IsClearRunning(AiObjectContext* context)
{
    // mod-dungeon-clear owns this value. It is null while no clear runs, and an unknown name has no value.
    auto* partyTank = dynamic_cast<Value<Player*>*>(context->GetUntypedValue("dungeon clear party tank"));
    return partyTank && partyTank->Get();
}
}  // namespace

bool IsDungeonOrWorldBoss(Unit const* unit)
{
    Creature const* creature = unit ? unit->ToCreature() : nullptr;
    return creature && (creature->IsDungeonBoss() || creature->isWorldBoss());
}

TrashFight ReadTrashFight(PlayerbotAI* botAI, float memberRange)
{
    TrashFight result;
    Player* bot = botAI->GetBot();

    Map* map = bot->GetMap();
    Group* group = bot->GetGroup();
    if (!map || !map->IsDungeon() || !group)
        return result;

    result.inGroupInstance = true;

    float const sight = sPlayerbotAIConfig.SightDistance;
    std::string const strategy = botAI->GetInstanceStrategy();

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
            if (IsDungeonOrWorldBoss(attacker))
            {
                result.boss = true;
                result.ownTactic = result.ownTactic || WaitForTank::HasOwnTactic(strategy, attacker->GetEntry());
            }

            if (std::find(result.mobs.begin(), result.mobs.end(), guid) == result.mobs.end())
                result.mobs.push_back(guid);
        }
    }

    // The fight is read also while a clear runs, so a clear that stops mid-fight starts no new wait.
    result.encounter = EncounterHelpers::IsEncounterInProgress(bot, bot->GetMapId());
    result.clear = IsClearRunning(botAI->GetAiObjectContext());
    return result;
}
