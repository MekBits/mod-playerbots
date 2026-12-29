/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZGActions.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "ZGHelpers.h"

// The multiplier only blocks what is new: swings, shots, channels and pets go on by themselves.
bool HighPriestThekalStopAttackingHeldMemberAction::Execute(Event /*event*/)
{
    ZulGurubHelpers::ThekalTrio const trio = ZulGurubHelpers::GetThekalTrio(bot);
    bool stopped = false;
    for (Unit* member : trio.held)
        stopped |= EncounterHelpers::StopAttackingTarget(bot, member);

    for (Unit* controlled : bot->m_Controlled)
    {
        if (EncounterHelpers::IsControllableMinion(controlled) && trio.IsHeld(controlled->GetVictim()))
            stopped |= EncounterHelpers::CommandPetAttack(controlled->ToCreature(), trio.above.front());
    }

    return stopped;
}

bool BloodlordMandokirStopCausingThreatAction::Execute(Event /*event*/)
{
    bot->AttackStop();
    bot->CastStop();
    return true;
}

bool BloodlordMandokirStopCausingThreatAction::isUseful()
{
    // False when nothing runs, so the bot can still move. The multiplier blocks new attacks and casts.
    return bot->GetVictim() || bot->IsNonMeleeSpellCast(false);
}

bool HighPriestVenoxisAvoidHolyWrathAction::Execute(Event /*event*/)
{
    Position const* spot = ZulGurubHelpers::FindVenoxisWrathSpot(bot);
    return spot && MoveTo(ZulGurubHelpers::ZG_MAP_ID, spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ(),
                          false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool JindoTheHexxerMarkTotemOrWardAction::Execute(Event /*event*/)
{
    return EncounterHelpers::MarkTargetWithSkull(bot, ZulGurubHelpers::FindJindoSkullTarget(bot));
}
