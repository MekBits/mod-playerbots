/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ20ACTIONS_H
#define PLAYERBOTS_AQ20ACTIONS_H

#include "AttackAction.h"
#include "EncounterHelpers.h"
#include "MovementActions.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include <vector>

class Aq20UseCrystalAction : public MovementAction
{
public:
    Aq20UseCrystalAction(PlayerbotAI* botAI, std::string const name = "aq20 use crystal") : MovementAction(botAI, name) {}
    bool Execute(Event event) override;
};

class OssirianSetPetStanceAction : public Action
{
public:
    OssirianSetPetStanceAction(PlayerbotAI* botAI, std::string const name = "ossirian set pet stance")
        : Action(botAI, name) {}
    bool Execute(Event event) override;
    bool HasSavedStances() const { return !_previousReactStates.empty(); }

private:
    std::vector<EncounterHelpers::SavedMinionStance> _previousReactStates;
};

class OssirianHoldAttackAction : public Action
{
public:
    OssirianHoldAttackAction(PlayerbotAI* botAI, std::string const name = "ossirian hold attack")
        : Action(botAI, name) {}
    bool Execute(Event event) override;
};

class KurinnaxxLeaveSandTrapAction : public MovementAction
{
public:
    KurinnaxxLeaveSandTrapAction(PlayerbotAI* botAI, std::string const name = "kurinnaxx leave sand trap")
        : MovementAction(botAI, name) {}
    bool Execute(Event event) override;
};

class MoamShieldAction : public Action
{
public:
    MoamShieldAction(PlayerbotAI* botAI, std::string const name = "moam shield") : Action(botAI, name) {}
    bool Execute(Event event) override;
};

class AyamissKillLarvaAction : public AttackAction
{
public:
    AyamissKillLarvaAction(PlayerbotAI* botAI, std::string const name = "ayamiss kill larva")
        : AttackAction(botAI, name) {}
    bool Execute(Event event) override;
};
#endif
