/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZGACTIONS_H
#define PLAYERBOTS_ZGACTIONS_H

#include "Action.h"
#include "MovementActions.h"

class HighPriestThekalStopAttackingHeldMemberAction : public Action
{
public:
    HighPriestThekalStopAttackingHeldMemberAction(PlayerbotAI* botAI)
        : Action(botAI, "high priest thekal stop attacking held member")
    {
    }

    bool Execute(Event event) override;
};

class BloodlordMandokirStopCausingThreatAction : public Action
{
public:
    BloodlordMandokirStopCausingThreatAction(PlayerbotAI* botAI)
        : Action(botAI, "bloodlord mandokir stop causing threat")
    {
    }

    bool Execute(Event event) override;
    bool isUseful() override;
};

class HighPriestVenoxisAvoidHolyWrathAction : public MovementAction
{
public:
    HighPriestVenoxisAvoidHolyWrathAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "high priest venoxis avoid holy wrath")
    {
    }

    bool Execute(Event event) override;
};

class JindoTheHexxerMarkTotemOrWardAction : public Action
{
public:
    JindoTheHexxerMarkTotemOrWardAction(PlayerbotAI* botAI) : Action(botAI, "jin'do the hexxer mark totem or ward") {}

    bool Execute(Event event) override;
};

#endif
