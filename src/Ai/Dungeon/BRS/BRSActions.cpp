/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BRSActions.h"
#include "BRSHelpers.h"
#include "Playerbots.h"

bool BlackrockSpireDrakkisathHoldAction::Execute(Event event)
{
    Unit* boss = BlackrockSpireHelpers::GetDrakkisathToHold(botAI);
    if (!boss)
        return false;

    if (AI_VALUE(Unit*, "current target") != boss && !Attack(boss))
        return false;

    return boss->GetVictim() == bot || botAI->DoSpecificAction("taunt spell", event, true);
}
