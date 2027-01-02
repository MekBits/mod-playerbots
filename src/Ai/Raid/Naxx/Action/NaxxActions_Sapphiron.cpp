/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include <algorithm>
#include <array>
#include <cmath>

#include "GameObject.h"
#include "NaxxActions.h"
#include "NaxxBossHelper.h"
#include "NaxxSpellIds.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"

bool SapphironGroundPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        if (AI_VALUE2(bool, "has aggro", "current target"))
            return MoveTo(MAP_NAXXRAMAS, helper.mainTankPos.first, helper.mainTankPos.second, helper.GENERIC_HEIGHT, false, false, false,
                          false, MovementPriority::MOVEMENT_COMBAT);

        return false;
    }
    if (helper.IsInCleave())
        return MoveToFlank();

    if (helper.JustLanded())
    {
        uint32 index = botAI->GetGroupSlotIndex(bot);
        float start_angle = 0.85 * M_PI;
        float offset_angle = M_PI * 0.02 * index;
        float angle = start_angle + offset_angle;
        float distance;
        if (PlayerbotAI::IsRanged(bot))
            distance = 35.0f;
        else if (PlayerbotAI::IsHeal(bot))
            distance = 30.0f;
        else
            distance = 5.0f;

        float posX = helper.center.first + cos(angle) * distance;
        float posY = helper.center.second + sin(angle) * distance;
        if (MoveTo(MAP_NAXXRAMAS, posX, posY, helper.GENERIC_HEIGHT, false, false, false, false, MovementPriority::MOVEMENT_COMBAT))
            return true;

        return MoveInside(MAP_NAXXRAMAS, posX, posY, helper.GENERIC_HEIGHT, 2.0f, MovementPriority::MOVEMENT_COMBAT);
    }
    else
    {
        std::vector<float> dest;
        if (helper.FindPosToAvoidChill(dest))
            return MoveTo(MAP_NAXXRAMAS, dest[0], dest[1], dest[2], false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
    }
    return false;
}

// To his side, a little to the rear: out of the Cleave in front and short of the Tail Sweep behind.
bool SapphironGroundPositionAction::MoveToFlank()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "sapphiron");
    if (!boss)
        return false;

    float const side = botAI->GetGroupSlotIndex(bot) % 2 ? 0.6f : -0.6f;
    float const angle = boss->GetOrientation() + side * float(M_PI);
    float const distance = boss->GetCombatReach();
    return MoveTo(MAP_NAXXRAMAS, boss->GetPositionX() + cos(angle) * distance, boss->GetPositionY() + sin(angle) * distance,
                  helper.GENERIC_HEIGHT, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool SapphironFlightPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    if (IsNaxx40(bot))
    {
        if (WorldObject* cover = helper.GetCover())
            return MoveBehindCover(cover);

        return MoveToSpreadSpot();
    }

    if (helper.WaitForExplosion())
        return MoveToNearestIcebolt();
    else
    {
        std::vector<float> dest;
        if (helper.FindPosToAvoidChill(dest))
            return MoveTo(MAP_NAXXRAMAS, dest[0], dest[1], dest[2], false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
    }
    return false;
}

bool SapphironFlightPositionAction::MoveBehindCover(WorldObject* cover)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "sapphiron");
    if (!boss || cover == bot)
        return false;

    // The breath spares who stands within 2 yd of the line from him through the frozen player, at most 10 yd behind.
    float const angle = boss->GetAngle(cover);
    float const x = cover->GetPositionX() + cos(angle) * 3.0f;
    float const y = cover->GetPositionY() + sin(angle) * 3.0f;
    if (bot->GetExactDist2d(x, y) <= 0.5f)
        return false;

    return MoveTo(MAP_NAXXRAMAS, x, y, helper.GENERIC_HEIGHT, false, false, false, true, MovementPriority::MOVEMENT_FORCED);
}

// One spot for every member of the raid, each more than 10 yd from the next.
bool SapphironFlightPositionAction::MoveToSpreadSpot()
{
    static constexpr std::array<std::pair<float, uint32>, 3> RINGS = {{{12.0f, 7}, {23.5f, 14}, {35.0f, 20}}};

    uint32 slot = uint32(std::max(botAI->GetGroupSlotIndex(bot), 0)) % 41;
    for (auto const& [radius, spots] : RINGS)
    {
        if (slot >= spots)
        {
            slot -= spots;
            continue;
        }

        float const angle = 2.0f * float(M_PI) * slot / spots;
        float const x = helper.center.first + cos(angle) * radius;
        float const y = helper.center.second + sin(angle) * radius;
        if (bot->GetExactDist2d(x, y) <= 1.0f)
            return false;

        return MoveTo(MAP_NAXXRAMAS, x, y, helper.GENERIC_HEIGHT, false, false, false, false,
                      MovementPriority::MOVEMENT_COMBAT);
    }

    return false;
}

bool SapphironFlightPositionAction::MoveToNearestIcebolt()
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Player* playerWithIcebolt = nullptr;
    float minDistance;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (NaxxSpellIds::HasAnyAura(member, {NaxxSpellIds::Icebolt10, NaxxSpellIds::Icebolt25}) ||
            botAI->HasAura("icebolt", member, false, false, -1, true))
        {
            if (!playerWithIcebolt || minDistance > bot->GetDistance(member))
            {
                playerWithIcebolt = member;
                minDistance = bot->GetDistance(member);
            }
        }
    }
    if (playerWithIcebolt)
    {
        Unit* boss = AI_VALUE2(Unit*, "find target", "sapphiron");
        if (boss)
        {
            float angle = boss->GetAngle(playerWithIcebolt);
            float posX = playerWithIcebolt->GetPositionX() + cos(angle) * 3.0f;
            float posY = playerWithIcebolt->GetPositionY() + sin(angle) * 3.0f;
            if (MoveTo(MAP_NAXXRAMAS, posX, posY, helper.GENERIC_HEIGHT, false, false, false, false, MovementPriority::MOVEMENT_COMBAT))
                return true;

            return MoveNear(playerWithIcebolt->GetMapId(), playerWithIcebolt->GetPositionX(), playerWithIcebolt->GetPositionY(),
                            playerWithIcebolt->GetPositionZ(), 3.0f, MovementPriority::MOVEMENT_COMBAT);
        }
    }
    return false;
}
