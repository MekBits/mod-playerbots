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
        creators["vanilla-runout"] = &RunOutStrategyContext::vanilla_runout;
    }

private:
    static Strategy* vanilla_runout(PlayerbotAI* botAI) { return new VanillaDungeonRunOutStrategy(botAI); }
};

class RunOutActionContext : public NamedObjectContext<Action>
{
public:
    RunOutActionContext() { creators["run out of attack"] = &RunOutActionContext::run_out_of_attack; }

private:
    static Action* run_out_of_attack(PlayerbotAI* botAI) { return new RunOutOfAttackAction(botAI); }
};

class RunOutTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RunOutTriggerContext() { creators["run out attack"] = &RunOutTriggerContext::run_out_attack; }

private:
    static Trigger* run_out_attack(PlayerbotAI* botAI) { return new RunOutAttackTrigger(botAI); }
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
    RunOutValueContext() { creators["run out caster"] = &RunOutValueContext::run_out_caster; }

private:
    static UntypedValue* run_out_caster(PlayerbotAI* botAI) { return new RunOutCasterValue(botAI); }
};

#endif
