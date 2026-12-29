/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq20Multipliers.h"
#include "Aq20Utils.h"
#include "AttackAction.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"

float AyamissKeepLarvaMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<DpsAssistAction*>(action) || !RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Ayamiss))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && target->GetEntry() == AYAMISS_LARVA_ENTRY ? 0.0f : 1.0f;
}

float OssirianHoldAtCrystalMultiplier::GetValue(Action* action)
{
    // ReachTargetAction covers reach melee and reach spell; Charge is a CastReachTargetSpellAction.
    bool const walk = dynamic_cast<ReachTargetAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action) ||
                      dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<RearFlankAction*>(action) ||
                      dynamic_cast<SetFacingTargetAction*>(action);
    bool const heal = dynamic_cast<CastHealingSpellAction*>(action);
    if (!walk && !heal && !dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    if (!RaidAq20Utils::IsInEncounter(bot, Aq20Encounter::Ossirian))
        return 1.0f;

    Unit* ossirian = RaidAq20Utils::GetOssirian(bot);
    if (heal)
        return RaidAq20Utils::IsHoldingHeal(bot, ossirian) ? 0.0f : 1.0f;

    if (walk)
    {
        GameObject* crystal = RaidAq20Utils::GetCrystalToReach(bot, ossirian);
        if (crystal && (crystal->HasGameObjectFlag(GO_FLAG_IN_USE) ||
                        ossirian->GetExactDist(crystal) > OSSIRIAN_CRYSTAL_CLICK_RANGE))
            return 0.0f;
    }

    if (action->GetTarget() != ossirian || !EncounterHelpers::IsDpsHoldCandidate(bot, action) ||
        EncounterHelpers::IsBlinkOrDisengage(bot, action) || !RaidAq20Utils::IsHoldingAttack(bot, ossirian))
        return 1.0f;

    return EncounterHelpers::GetDpsHoldValue(bot, action);
}
