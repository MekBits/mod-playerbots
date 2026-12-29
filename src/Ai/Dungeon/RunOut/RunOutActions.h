/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RUNOUTACTIONS_H
#define PLAYERBOTS_RUNOUTACTIONS_H

#include "MovementActions.h"
#include "Position.h"

class RunOutOfAttackAction : public MovementAction
{
public:
    RunOutOfAttackAction(PlayerbotAI* botAI) : MovementAction(botAI, "run out of attack") {}
    bool Execute(Event event) override;
    bool isUseful() override;

private:
    Position _spot;
    uint32 _spotSince = 0;
    uint32 _lastSearch = 0;
    bool _hasSpot = false;
};

#endif
