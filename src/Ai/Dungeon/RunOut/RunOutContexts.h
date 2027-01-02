/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RUNOUTCONTEXTS_H
#define PLAYERBOTS_RUNOUTCONTEXTS_H

#include "Creature.h"
#include "Group.h"
#include "NamedObjectContext.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RunOutActions.h"
#include "RunOutShared.h"
#include "RunOutStrategy.h"
#include "RunOutTriggers.h"
#include "Value.h"

class RunOutStrategyContext : public NamedObjectContext<Strategy>
{
public:
    RunOutStrategyContext() : NamedObjectContext<Strategy>(false, false)
    {
        Register<VanillaDungeonRunOutStrategy>("vanilla-runout");
    }
};

class RunOutActionContext : public NamedObjectContext<Action>
{
public:
    RunOutActionContext() { Register<RunOutOfAttackAction>("run out of attack"); }
};

class RunOutTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RunOutTriggerContext() { Register<RunOutAttackTrigger>("run out attack"); }
};

// Not "attackers" or "current target": both drop Doan while he stands in his bubble.
class RunOutCasterValue : public ObjectGuidCalculatedValue
{
public:
    RunOutCasterValue(PlayerbotAI* botAI)
        : ObjectGuidCalculatedValue(botAI, "run out caster", RunOut::CASTER_SCAN_INTERVAL)
    {
    }

protected:
    ObjectGuid Calculate() override
    {
        if (ObjectGuid const guid = FindCaster(bot))
            return guid;

        Group* group = bot->GetGroup();
        if (!group)
            return ObjectGuid::Empty;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member != bot && member->IsInMap(bot))
            {
                if (ObjectGuid const guid = FindCaster(member))
                    return guid;
            }
        }

        return ObjectGuid::Empty;
    }

private:
    static ObjectGuid FindCaster(Player* player)
    {
        for (auto const& [guid, combatRef] : player->GetCombatManager().GetPvECombatRefs())
        {
            Creature* creature = combatRef->GetOther(player)->ToCreature();
            if (creature && creature->IsAlive() && RunOut::IsRunOutCreature(creature->GetEntry()))
                return guid;
        }

        return ObjectGuid::Empty;
    }
};

class RunOutValueContext : public NamedObjectContext<UntypedValue>
{
public:
    RunOutValueContext() { Register<RunOutCasterValue>("run out caster"); }
};

#endif
