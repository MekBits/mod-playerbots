/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TRASHFIGHT_H
#define PLAYERBOTS_TRASHFIGHT_H

#include <vector>

#include "ObjectGuid.h"

class PlayerbotAI;
class Unit;

// A group's fight in an instance as one bot reads it: what tells a trash fight from a boss fight, and the creatures
// that have a threat entry on a member.
struct TrashFight
{
    bool inGroupInstance = false;  // nothing below is read outside an instance or without a group
    bool fight = false;            // a member is in combat
    bool boss = false;             // a boss is among `mobs` ...
    bool ownTactic = false;        // ... and the map's strategy handles it
    bool encounter = false;        // an instance encounter is running
    bool clear = false;            // a clear of mod-dungeon-clear is running
    std::vector<ObjectGuid> mobs;
};

bool IsDungeonOrWorldBoss(Unit const* unit);
// Reads the members within `memberRange` of the bot.
TrashFight ReadTrashFight(PlayerbotAI* botAI, float memberRange);

#endif
