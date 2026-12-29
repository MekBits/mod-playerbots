/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RUNOUTTRIGGERS_H
#define PLAYERBOTS_RUNOUTTRIGGERS_H

#include "Trigger.h"

class RunOutAttackTrigger : public Trigger
{
public:
    RunOutAttackTrigger(PlayerbotAI* botAI) : Trigger(botAI, "run out attack") {}
    bool IsActive() override;
};

#endif
