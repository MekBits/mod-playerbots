/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BRSMULTIPLIERS_H
#define PLAYERBOTS_BRSMULTIPLIERS_H

#include "Multiplier.h"

// No bot taunts General Drakkisath off another tank, directly, by area or through a friend he attacks: the taunt is
// then down when Conflagration needs it.
class BlackrockSpireDrakkisathTauntMultiplier : public Multiplier
{
public:
    BlackrockSpireDrakkisathTauntMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "drakkisath taunt") {}
    float GetValue(Action* action) override;
};

#endif
