/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TRASHFIGHTVALUE_H
#define PLAYERBOTS_TRASHFIGHTVALUE_H

#include "ObjectGuid.h"
#include "Value.h"
#include <vector>

class PlayerbotAI;
class Unit;

// The group's fight as the bot sees it (the wait reads it for the whole group). `applies` is false outside an
// instance, without a group, while a dungeon clear runs and in a boss fight. `waits` is the same for the wait, but it
// stays true in a fight with a boss that the map's strategy does not handle. `fight` is true while a group member
// is in combat (the pack check reads it), and `mobs` are the creatures that have a threat entry on a group member.
// `mobInCombat` is true when `mobs` is not empty: the wait's fight starts with it, not with a member's combat
// flag. All are read in an instance with a group whether or not `applies`.
struct TrashFight
{
    bool applies = false;
    bool waits = false;
    bool fight = false;
    bool mobInCombat = false;
    std::vector<ObjectGuid> mobs;
};

class TrashFightValue : public CalculatedValue<TrashFight>
{
public:
    TrashFightValue(PlayerbotAI* botAI) : CalculatedValue<TrashFight>(botAI, "trash fight", 250) {}

    TrashFight Calculate() override;

    static bool IsBoss(Unit const* unit);
    // The fight of the members within `memberRange` of the bot. `applies` does not look at the bot's target.
    static TrashFight Read(PlayerbotAI* botAI, float memberRange);
};

#endif
