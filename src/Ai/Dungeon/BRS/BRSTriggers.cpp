/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BRSTriggers.h"
#include "BRSHelpers.h"
#include "Playerbots.h"

bool BlackrockSpireDrakkisathTankSwapTrigger::IsActive()
{
    Unit* boss = BlackrockSpireHelpers::GetDrakkisathToHold(botAI);
    if (!boss)
        return false;

    return AI_VALUE(Unit*, "current target") != boss || boss->GetVictim() != bot;
}
