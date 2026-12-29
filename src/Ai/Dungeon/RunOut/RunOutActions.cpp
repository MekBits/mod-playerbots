/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RunOutActions.h"
#include "MaraShared.h"
#include "Playerbots.h"
#include "RunOutShared.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <cmath>

using namespace RunOut;

namespace
{
// Doan's round room has one door, so no straight step leaves his sight; these lie in the corridor beside it.
std::array<Position, 2> const DETONATION_REFUGES = {Position(178.3f, -418.7f, 19.0f),
                                                    Position(178.3f, -438.7f, 19.0f)};
}  // namespace

bool RunOutOfAttackAction::Execute(Event /*event*/)
{
    Danger const danger = GetDanger(bot, AI_VALUE(ObjectGuid, "run out caster"));
    if (!danger.caster)
        return false;

    if (_hasSpot && bot->isMoving() && GetMSTimeDiffToNow(_spotSince) < SPOT_MAX_AGE &&
        !IsSpotInReach(danger, bot, _spot, REACH_MARGIN))
        return true;

    if (_lastSearch && GetMSTimeDiffToNow(_lastSearch) < SEARCH_COOLDOWN)
        return false;

    if (!IsMovingAllowed() || IsWaitingForLastMove(MovementPriority::MOVEMENT_FORCED))
        return false;

    auto const& idle = AI_VALUE_REF(GuidVector, "maraudon idle enemies");
    auto const go = [&](Position const& spot, bool exactWaypoint)
    {
        // A channel keeps the bot in place, but only a bot with a spot gives up its cast.
        bot->CastStop();
        if (!MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                    false, exactWaypoint, MovementPriority::MOVEMENT_FORCED, true))
            return false;

        _spot = spot;
        _spotSince = getMSTime();
        _hasSpot = true;
        return true;
    };

    if (danger.attack->spell == SPELL_DETONATION)
    {
        std::array<Position, 2> refuges = DETONATION_REFUGES;
        std::sort(refuges.begin(), refuges.end(),
                  [&](Position const& a, Position const& b) { return bot->GetExactDist(a) < bot->GetExactDist(b); });
        for (Position const& refuge : refuges)
        {
            if (!IsSpotInReach(danger, bot, refuge, REACH_MARGIN) &&
                !Maraudon::IsSpotNearIdleEnemy(bot, idle, refuge) && go(refuge, true))
                return true;
        }
    }

    float const distance = danger.attack->radius + SPOT_EXTRA_DISTANCE;
    float const away = danger.caster->GetAngle(bot);
    for (float offset : {0.0f, float(M_PI / 4), float(-M_PI / 4), float(M_PI / 2), float(-M_PI / 2),
                         float(3 * M_PI / 4), float(-3 * M_PI / 4), float(M_PI)})
    {
        float x = danger.caster->GetPositionX() + std::cos(away + offset) * distance;
        float y = danger.caster->GetPositionY() + std::sin(away + offset) * distance;
        float z = bot->GetPositionZ();
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z))
            continue;

        // The collision check follows the path mesh, which can run down a steep side past a cliff edge.
        if (std::abs(z - bot->GetPositionZ()) > bot->GetExactDist2d(x, y))
            continue;

        Position const spot(x, y, z);
        if (IsSpotInReach(danger, bot, spot, REACH_MARGIN) || Maraudon::IsSpotNearIdleEnemy(bot, idle, spot))
            continue;

        if (go(spot, false))
            return true;
    }

    _lastSearch = getMSTime();
    return false;
}

// A queued step can run after the attack ended or the group changed, so the trigger's gate runs again.
bool RunOutOfAttackAction::isUseful()
{
    Danger const danger = GetDanger(bot, AI_VALUE(ObjectGuid, "run out caster"));
    return danger.caster && ShouldLeave(bot, danger) && IsSpotInReach(danger, bot, bot->GetPosition(), REACH_MARGIN);
}
