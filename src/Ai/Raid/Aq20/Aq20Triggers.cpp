/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq20Triggers.h"
#include "Aq20Actions.h"
#include "Aq20Utils.h"

bool Aq20MoveToCrystalTrigger::IsActive()
{
    if (!RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Ossirian))
        return false;

    return RaidAq20Utils::GetCrystalToReach(bot, RaidAq20Utils::GetOssirian(bot)) != nullptr;
}

bool OssirianPetStanceTrigger::IsActive()
{
    if (!EncounterHelpers::HasControllableMinion(bot))
        return false;

    Unit* ossirian =
        RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Ossirian) ? RaidAq20Utils::GetOssirian(bot) : nullptr;
    if (ossirian && RaidAq20Utils::IsHoldingForCrystal(bot, ossirian))
        return EncounterHelpers::IsMinionStanceWrongForHold(bot, true);

    // Out of the hold: only a stance this action set is given back.
    auto* action =
        static_cast<OssirianSetPetStanceAction*>(botAI->GetAiObjectContext()->GetAction("ossirian set pet stance"));
    return action && action->HasSavedStances();
}

bool OssirianAttackHoldTrigger::IsActive()
{
    if (!RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Ossirian))
        return false;

    Unit* ossirian = RaidAq20Utils::GetOssirian(bot);
    return ossirian &&
           (!AI_VALUE(Unit*, "current target") || EncounterHelpers::IsAttackingTarget(bot, ossirian)) &&
           RaidAq20Utils::IsHoldingAttack(bot, ossirian);
}

bool AyamissLarvaTrigger::IsActive()
{
    if (!RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Ayamiss) || !PlayerbotAI::IsDps(bot))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsAlive() && target->GetEntry() == AYAMISS_LARVA_ENTRY)
        return false;

    return RaidAq20Utils::GetLarva(bot) != nullptr;
}

bool MoamArcaneEruptionTrigger::IsActive()
{
    if (bot->getClass() != CLASS_PRIEST || !RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Moam))
        return false;

    Unit* moam = RaidAq20Utils::GetMoam(bot);
    return moam && moam->GetPowerPct(POWER_MANA) >= MOAM_SHIELD_MANA_PCT &&
           RaidAq20Utils::GetMoamShieldTarget(botAI) != nullptr;
}

bool KurinnaxxSandTrapTrigger::IsActive()
{
    if (!RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Kurinnaxx))
        return false;

    std::vector<Position> traps = RaidAq20Utils::GetSandTraps(botAI);
    return !traps.empty() &&
           bot->GetExactDist2d(traps.front()) <= KURINNAXX_SAND_TRAP_RADIUS + KURINNAXX_SAND_TRAP_MARGIN;
}
