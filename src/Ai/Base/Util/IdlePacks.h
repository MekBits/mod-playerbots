/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_IDLEPACKS_H
#define PLAYERBOTS_IDLEPACKS_H

#include <functional>
#include <string>
#include <vector>

#include "IdlePackRules.h"
#include "MoveSplineInitArgs.h"
#include "ObjectGuid.h"

class PlayerbotAI;
class Unit;

// State of the "idle packs" value: guids, read times and the leg of the bot's own approach. A block is never kept;
// it is asked again each time.
struct IdlePacksState
{
    struct PathRead
    {
        ObjectGuid target;
        bool cut = false;
        uint32 read = 0;
    };

    std::vector<ObjectGuid> creatures;  // candidates of the last search
    uint32 searched = 0;                // when it ran, 0 for never
    std::vector<PathRead> paths;        // whether the route to a target is cut, and when that was read
    ObjectGuid logged;                  // the target of the last "blocked" line
    ObjectGuid refused;                 // the target of the last "refused charge" line, cleared when not cut
    std::vector<IdlePackRules::Point> leg;  // the leg a checked approach started, empty when none is running
};

// Keeps a bot's own combat moves out of the range from which idle creatures attack, in trash fights in instances.
// Everything answers "safe" at once outside such a fight. The rules are in IdlePackRules.h.
namespace IdlePacks
{
// The target came from a player's order, which the pack check never overrules.
bool IsOrdered(PlayerbotAI* botAI, Unit* target);
// The target is out of the bot's reach and an idle pack cuts the route there. Not for an ordered target.
bool IsBlocked(PlayerbotAI* botAI, Unit* target);
// `choose` picks as it did before the pack check. The first pick that is not blocked is the answer.
Unit* FirstFree(PlayerbotAI* botAI, GuidSet exclusions, std::function<Unit*(GuidSet const&)> const& choose);
// Cuts the path to the part that is safe. False when too little of it is left to walk.
bool CutToSafe(PlayerbotAI* botAI, Unit* target, Movement::PointsArray& path);
// Notes the leg a checked approach has just started, so that it can be stopped when a pack comes over it.
void NoteLeg(PlayerbotAI* botAI, Unit* target, Movement::PointsArray const& leg);
// Stops the bot's own approach leg when what is left of it is no longer safe: never another combat move. True when
// it stopped. Only a point leg, never a follow.
bool StopUnsafeLeg(PlayerbotAI* botAI, Unit* target);
// The straight line from the bot to the target is not safe. Writes the "refused charge" line once, and only when
// `spell` could be cast on the target now and the target is in its range.
bool PullsOnLine(PlayerbotAI* botAI, Unit* target, std::string const& spell);
}  // namespace IdlePacks

#endif
