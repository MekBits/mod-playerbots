/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RunOutMultipliers.h"
#include "AttackAction.h"
#include "ChatShortcutActions.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"
#include "RunOutActions.h"
#include "RunOutShared.h"

using namespace RunOut;

float RunOutHoldMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;

    // Chat commands still work.
    if (dynamic_cast<RunOutOfAttackAction*>(action) || dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<FollowChatShortcutAction*>(action) || action->IsReaction())
        return 1.0f;

    Danger const danger = GetDanger(bot, AI_VALUE(ObjectGuid, "run out caster"));
    if (!danger.caster || !ShouldLeave(bot, danger))
        return 1.0f;

    return bot->GetExactDist(danger.caster) <= danger.attack->radius + HOLD_EXTRA_DISTANCE ? 0.0f : 1.0f;
}
