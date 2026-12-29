/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BRSHELPERS_H
#define PLAYERBOTS_BRSHELPERS_H

#include "PlayerbotAI.h"

class Unit;

namespace BlackrockSpireHelpers
{
    enum BlackrockSpireNpcs : uint32
    {
        NPC_GENERAL_DRAKKISATH = 10363,
    };

    enum BlackrockSpireSpells : uint32
    {
        // General Drakkisath's Conflagration, on the tank he has just taken.
        SPELL_CONFLAGRATION = 16805,
    };

    // The boss this bot must hold now, or nullptr. Only one tank in the group holds him at a time.
    Unit* GetDrakkisathToHold(PlayerbotAI* botAI);
}

#endif
