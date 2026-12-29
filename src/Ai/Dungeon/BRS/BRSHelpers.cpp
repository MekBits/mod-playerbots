/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BRSHelpers.h"
#include "AiObjectContext.h"
#include "Group.h"
#include "GroupReference.h"
#include "Playerbots.h"
#include <vector>

namespace BlackrockSpireHelpers
{
    Unit* GetDrakkisathToHold(PlayerbotAI* botAI)
    {
        Player* bot = botAI->GetBot();
        if (!bot->IsAlive() || !PlayerbotAI::IsTank(bot) || bot->HasAura(SPELL_CONFLAGRATION))
            return nullptr;

        AiObjectContext* context = botAI->GetAiObjectContext();
        Unit* boss = AI_VALUE2(Unit*, "find target", "general drakkisath");
        if (!boss || !boss->IsAlive())
            return nullptr;

        Group const* group = bot->GetGroup();
        if (!group)
            return nullptr;

        // Group scan, only for a tank bot that is fighting him. The group holds at most ten members.
        bool hasConflagration = false;
        std::vector<Player*> freeTanks;
        for (GroupReference const* gref = group->GetFirstMember(); gref; gref = gref->next())
        {
            Player* member = gref->GetSource();
            if (!member || !member->IsAlive() || !bot->IsInMap(member) || !PlayerbotAI::IsTank(member))
                continue;

            if (member->HasAura(SPELL_CONFLAGRATION))
                hasConflagration = true;
            else
                freeTanks.push_back(member);
        }

        if (!hasConflagration)
            return nullptr;

        // The tank he attacks keeps him, even a real player. Otherwise the first bot in group order does.
        Unit* victim = boss->GetVictim();
        Player* holder = nullptr;
        for (Player* tank : freeTanks)
        {
            if (tank == victim)
                holder = tank;
        }
        if (!holder)
        {
            for (Player* tank : freeTanks)
            {
                if (GET_PLAYERBOT_AI(tank))
                {
                    holder = tank;
                    break;
                }
            }
        }

        return holder == bot ? boss : nullptr;
    }
}
