/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OrderedTarget.h"

#include <algorithm>

#include "Group.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"

bool IsOrderedTarget(PlayerbotAI* botAI, Unit* target)
{
    if (!target)
        return false;

    Group* group = botAI->GetBot()->GetGroup();
    if (group && group->GetTargetIcon(RtiTargetValue::skullIndex) == target->GetGUID())
        return true;

    GuidVector const& ordered = botAI->GetAiObjectContext()->GetValue<GuidVector>("prioritized targets")->RefGet();
    return std::find(ordered.begin(), ordered.end(), target->GetGUID()) != ordered.end();
}
