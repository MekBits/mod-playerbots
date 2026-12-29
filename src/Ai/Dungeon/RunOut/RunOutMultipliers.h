/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RUNOUTMULTIPLIERS_H
#define PLAYERBOTS_RUNOUTMULTIPLIERS_H

#include "Multiplier.h"

class RunOutHoldMultiplier : public Multiplier
{
public:
    RunOutHoldMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "run out hold") {}
    float GetValue(Action* action) override;
};

#endif
