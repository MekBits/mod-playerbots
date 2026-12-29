/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZGTRIGGERCONTEXT_H
#define PLAYERBOTS_ZGTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "ZGTriggers.h"

class RaidZulGurubTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidZulGurubTriggerContext()
    {
        // High Priest Thekal
        creators["high priest thekal held member"] = &RaidZulGurubTriggerContext::high_priest_thekal_held_member;

        // Bloodlord Mandokir
        creators["bloodlord mandokir threatening gaze"] =
            &RaidZulGurubTriggerContext::bloodlord_mandokir_threatening_gaze;

        // High Priest Venoxis
        creators["high priest venoxis holy wrath"] = &RaidZulGurubTriggerContext::high_priest_venoxis_holy_wrath;

        // Jin'do the Hexxer
        creators["jin'do the hexxer totem or ward"] = &RaidZulGurubTriggerContext::jindo_the_hexxer_totem_or_ward;
    }

private:
    static Trigger* high_priest_thekal_held_member(PlayerbotAI* botAI)
    {
        return new HighPriestThekalHeldMemberTrigger(botAI);
    }

    static Trigger* bloodlord_mandokir_threatening_gaze(PlayerbotAI* botAI)
    {
        return new BloodlordMandokirThreateningGazeTrigger(botAI);
    }

    static Trigger* high_priest_venoxis_holy_wrath(PlayerbotAI* botAI)
    {
        return new HighPriestVenoxisHolyWrathTrigger(botAI);
    }

    static Trigger* jindo_the_hexxer_totem_or_ward(PlayerbotAI* botAI)
    {
        return new JindoTheHexxerTotemOrWardTrigger(botAI);
    }
};

#endif
