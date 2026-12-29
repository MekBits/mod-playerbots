/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZGTriggers.h"
#include "Playerbots.h"
#include "ZGHelpers.h"

using namespace ZulGurubHelpers;

bool HighPriestThekalHeldMemberTrigger::IsActiveInEncounter() { return !GetThekalTrio(bot).held.empty(); }

bool BloodlordMandokirThreateningGazeTrigger::IsActiveInEncounter() { return IsGazedByMandokir(bot); }

bool HighPriestVenoxisHolyWrathTrigger::IsActiveInEncounter() { return FindVenoxisWrathSpot(bot) != nullptr; }

bool JindoTheHexxerTotemOrWardTrigger::IsActiveInEncounter()
{
    return FindJindoSkullTarget(bot) != nullptr;
}
