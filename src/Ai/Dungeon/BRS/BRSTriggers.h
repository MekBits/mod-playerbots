/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BRSTRIGGERS_H
#define PLAYERBOTS_BRSTRIGGERS_H

#include "Trigger.h"

class BlackrockSpireDrakkisathTankSwapTrigger : public Trigger
{
public:
    BlackrockSpireDrakkisathTankSwapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "drakkisath tank swap") {}
    bool IsActive() override;
};

#endif
