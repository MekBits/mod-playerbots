/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq20Actions.h"
#include "Aq20Utils.h"
#include <cmath>

namespace
{
// Each bot has its own spot by the crystal, so a repeated call asks for the same path.
uint32 const CRYSTAL_STAND_SLOTS = 8;
float const CRYSTAL_STAND_RADIUS = 3.0f;
}  // namespace

bool Aq20UseCrystalAction::Execute(Event /*event*/)
{
    Unit* boss = RaidAq20Utils::GetOssirian(bot);
    GameObject* crystal = RaidAq20Utils::GetCrystalToReach(bot, boss);
    if (!crystal)
        return false;

    if (bot->GetDistance(crystal) > INTERACTION_DISTANCE)
    {
        // MoveTo refuses to repeat an order for 5 s, also when something stopped the bot on its way.
        if (!bot->isMoving() && IsMovingAllowed() && !bot->IsMovementPreventedByCasting())
            AI_VALUE(LastMovement&, "last movement").msTime = 0;

        float const angle = 2.0f * static_cast<float>(M_PI) * (bot->GetGUID().GetCounter() % CRYSTAL_STAND_SLOTS) /
                            CRYSTAL_STAND_SLOTS;
        return MoveTo(bot->GetMapId(), crystal->GetPositionX() + std::cos(angle) * CRYSTAL_STAND_RADIUS,
                      crystal->GetPositionY() + std::sin(angle) * CRYSTAL_STAND_RADIUS, crystal->GetPositionZ(), false,
                      false, false, false, MovementPriority::MOVEMENT_COMBAT);
    }

    // if we're already in range just wait here until it's time to activate crystal
    SetNextMovementDelay(500);

    // don't activate crystal if boss too far, or its cast already runs
    if (boss->GetExactDist(crystal) > OSSIRIAN_CRYSTAL_CLICK_RANGE || crystal->HasGameObjectFlag(GO_FLAG_IN_USE))
        return false;

    // don't activate crystal if boss doesn't have buff yet AND isn't going to have it soon
    // (the cast takes OSSIRIAN_CRYSTAL_CAST_MS, so click that early)
    if (!RaidAq20Utils::IsOssirianBuffActive(boss) &&
        RaidAq20Utils::GetOssirianDebuffTimeRemaining(boss) > OSSIRIAN_CRYSTAL_CAST_MS)
        return false;

    // this makes crystal do its animation (then disappear after)
    WorldPacket data1(CMSG_GAMEOBJ_USE);
    data1 << crystal->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(data1);

    // this makes crystal actually remove the buff and put on debuff (took a while to figure that out)
    WorldPacket data2(CMSG_GAMEOBJ_USE);
    data2 << crystal->GetGUID();
    bot->GetSession()->HandleGameobjectReportUse(data2);

    return true;
}

// Called-back pets still attack on their own unless passive. Pets are held until he is near the crystal and
// given their stance back after that and after the fight.
bool OssirianSetPetStanceAction::Execute(Event /*event*/)
{
    Unit* ossirian =
        RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Ossirian) ? RaidAq20Utils::GetOssirian(bot) : nullptr;
    bool const held = ossirian && RaidAq20Utils::IsHoldingForCrystal(bot, ossirian);
    return EncounterHelpers::SetMinionStancesForHold(bot, held, _previousReactStates);
}

// Wand, Auto Shot and white hits go on by themselves. A bot with no target gets him, to stay in its combat engine.
bool OssirianHoldAttackAction::Execute(Event /*event*/)
{
    Unit* ossirian = RaidAq20Utils::GetOssirian(bot);
    bool const selected = !AI_VALUE(Unit*, "current target") && EncounterHelpers::SelectTarget(botAI, ossirian);
    return EncounterHelpers::StopAttackingTarget(bot, ossirian) || selected;
}

bool MoamShieldAction::Execute(Event /*event*/)
{
    Player* target = RaidAq20Utils::GetMoamShieldTarget(botAI);
    return target && botAI->CastSpell("power word: shield", target);
}

bool AyamissKillLarvaAction::Execute(Event /*event*/)
{
    Creature* larva = RaidAq20Utils::GetLarva(bot);
    return larva && Attack(larva);
}

bool KurinnaxxLeaveSandTrapAction::Execute(Event /*event*/)
{
    std::vector<Position> traps = RaidAq20Utils::GetSandTraps(botAI);
    if (traps.empty())
        return false;

    Position const trap = traps.front();
    std::vector<Position> const otherTraps(traps.begin() + 1, traps.end());
    return StepOutOfArea(trap, KURINNAXX_SAND_TRAP_RADIUS, otherTraps) ||
           FleePosition(trap, KURINNAXX_SAND_TRAP_RADIUS);
}
