/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BRSTRIGGERCONTEXT_H
#define PLAYERBOTS_BRSTRIGGERCONTEXT_H

#include "BRSTriggers.h"
#include "NamedObjectContext.h"

class VanillaDungeonBlackrockSpireTriggerContext : public NamedObjectContext<Trigger>
{
public:
    VanillaDungeonBlackrockSpireTriggerContext()
    {
        creators["drakkisath tank swap"] = &VanillaDungeonBlackrockSpireTriggerContext::drakkisath_tank_swap;
    }

private:
    static Trigger* drakkisath_tank_swap(PlayerbotAI* botAI)
    {
        return new BlackrockSpireDrakkisathTankSwapTrigger(botAI);
    }
};

#endif
