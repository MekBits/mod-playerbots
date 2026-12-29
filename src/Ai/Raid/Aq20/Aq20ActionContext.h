/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ20ACTIONCONTEXT_H
#define PLAYERBOTS_AQ20ACTIONCONTEXT_H

#include "Action.h"
#include "Aq20Actions.h"
#include "NamedObjectContext.h"

class RaidAq20ActionContext : public NamedObjectContext<Action>
{
public:
    RaidAq20ActionContext()
    {
        creators["aq20 use crystal"] = &RaidAq20ActionContext::use_crystal;
        creators["ossirian set pet stance"] = &RaidAq20ActionContext::ossirian_set_pet_stance;
        creators["ossirian hold attack"] = &RaidAq20ActionContext::ossirian_hold_attack;
        creators["kurinnaxx leave sand trap"] = &RaidAq20ActionContext::kurinnaxx_leave_sand_trap;
        creators["ayamiss kill larva"] = &RaidAq20ActionContext::ayamiss_kill_larva;
        creators["moam shield"] = &RaidAq20ActionContext::moam_shield;
    }

private:
    static Action* use_crystal(PlayerbotAI* botAI) { return new Aq20UseCrystalAction(botAI); }
    static Action* ossirian_set_pet_stance(PlayerbotAI* botAI) { return new OssirianSetPetStanceAction(botAI); }
    static Action* ossirian_hold_attack(PlayerbotAI* botAI) { return new OssirianHoldAttackAction(botAI); }
    static Action* kurinnaxx_leave_sand_trap(PlayerbotAI* botAI) { return new KurinnaxxLeaveSandTrapAction(botAI); }
    static Action* ayamiss_kill_larva(PlayerbotAI* botAI) { return new AyamissKillLarvaAction(botAI); }
    static Action* moam_shield(PlayerbotAI* botAI) { return new MoamShieldAction(botAI); }
};

#endif
