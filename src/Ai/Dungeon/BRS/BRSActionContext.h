/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BRSACTIONCONTEXT_H
#define PLAYERBOTS_BRSACTIONCONTEXT_H

#include "BRSActions.h"
#include "NamedObjectContext.h"

class VanillaDungeonBlackrockSpireActionContext : public NamedObjectContext<Action>
{
public:
    VanillaDungeonBlackrockSpireActionContext()
    {
        creators["drakkisath hold"] = &VanillaDungeonBlackrockSpireActionContext::drakkisath_hold;
    }

private:
    static Action* drakkisath_hold(PlayerbotAI* botAI) { return new BlackrockSpireDrakkisathHoldAction(botAI); }
};

#endif
