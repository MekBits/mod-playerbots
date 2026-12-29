/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RunOutTriggers.h"
#include "Playerbots.h"
#include "RunOutShared.h"

using namespace RunOut;

bool RunOutAttackTrigger::IsActive()
{
    Danger const danger = GetDanger(bot, AI_VALUE(ObjectGuid, "run out caster"));
    return danger.caster && ShouldLeave(bot, danger) && IsSpotInReach(danger, bot, bot->GetPosition(), REACH_MARGIN);
}
