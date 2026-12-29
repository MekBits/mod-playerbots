/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZGACTIONCONTEXT_H
#define PLAYERBOTS_ZGACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "ZGActions.h"

class RaidZulGurubActionContext : public NamedObjectContext<Action>
{
public:
    RaidZulGurubActionContext()
    {
        // High Priest Thekal
        creators["high priest thekal stop attacking held member"] =
            &RaidZulGurubActionContext::high_priest_thekal_stop_attacking_held_member;

        // Bloodlord Mandokir
        creators["bloodlord mandokir stop causing threat"] =
            &RaidZulGurubActionContext::bloodlord_mandokir_stop_causing_threat;

        // High Priest Venoxis
        creators["high priest venoxis avoid holy wrath"] =
            &RaidZulGurubActionContext::high_priest_venoxis_avoid_holy_wrath;

        // Jin'do the Hexxer
        creators["jin'do the hexxer mark totem or ward"] =
            &RaidZulGurubActionContext::jindo_the_hexxer_mark_totem_or_ward;
    }

private:
    static Action* high_priest_thekal_stop_attacking_held_member(PlayerbotAI* botAI)
    {
        return new HighPriestThekalStopAttackingHeldMemberAction(botAI);
    }

    static Action* bloodlord_mandokir_stop_causing_threat(PlayerbotAI* botAI)
    {
        return new BloodlordMandokirStopCausingThreatAction(botAI);
    }

    static Action* high_priest_venoxis_avoid_holy_wrath(PlayerbotAI* botAI)
    {
        return new HighPriestVenoxisAvoidHolyWrathAction(botAI);
    }

    static Action* jindo_the_hexxer_mark_totem_or_ward(PlayerbotAI* botAI)
    {
        return new JindoTheHexxerMarkTotemOrWardAction(botAI);
    }
};

#endif
