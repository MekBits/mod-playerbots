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
        Register<HighPriestThekalHeldMemberTrigger>("high priest thekal held member");

        // Bloodlord Mandokir
        Register<BloodlordMandokirThreateningGazeTrigger>("bloodlord mandokir threatening gaze");

        // High Priest Venoxis
        Register<HighPriestVenoxisHolyWrathTrigger>("high priest venoxis holy wrath");

        // Jin'do the Hexxer
        Register<JindoTheHexxerTotemOrWardTrigger>("jin'do the hexxer totem or ward");
    }
};

#endif
