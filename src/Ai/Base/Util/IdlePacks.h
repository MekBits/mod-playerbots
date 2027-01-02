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

#include "EncounterHelpers.h"
#include "IdlePackRules.h"
#include "MoveSplineInitArgs.h"
#include "ObjectGuid.h"
#include "TrashFight.h"
#include "Value.h"

class PlayerbotAI;
class Unit;
class WorldObject;

// The trash fight the pack check reads, at most 250 ms old. `boss` is also set by a boss as the bot's target.
class TrashFightValue : public CalculatedValue<TrashFight>
{
public:
    TrashFightValue(PlayerbotAI* botAI) : CalculatedValue<TrashFight>(botAI, "trash fight", 250) {}

    TrashFight Calculate() override;
};

// State of the "idle packs" value: guids, read times and the leg of the bot's own approach. A block is never kept;
// it is asked again each time.
struct IdlePacksState
{
    struct PathRead
    {
        ObjectGuid mover;
        ObjectGuid target;
        bool cut = false;
        uint32 read = 0;
    };

    // A tank's way round a pack to a loose mob.
    struct Detour
    {
        ObjectGuid target;
        bool started = false;    // a leg of it was walked
        bool clockwise = false;  // the side it goes round
        uint32 planned = 0;      // when it was last looked for, 0 for never
        uint32 asked = 0;        // when it was last asked for
        std::vector<IdlePackRules::Point> way;  // the points to walk, empty when none was found
    };

    // The packs as one mover sees them in one world tick: the engine asks many times in a tick.
    struct Reading
    {
        uint32 tick = 0;
        ObjectGuid mover;
        ObjectGuid late;  // a goal that fights and that the view does not have yet
        std::vector<ObjectGuid> creatures;
        std::vector<IdlePackRules::Reach> reaches;
        std::vector<float> sightOffsets;
    };

    Reading reading;
    std::vector<Detour> detours;
    std::vector<ObjectGuid> creatures;  // candidates of the last search
    uint32 searched = 0;                // when it ran, 0 for never
    std::vector<PathRead> paths;        // whether the route to a target is cut, and when that was read
    ObjectGuid logged;                  // the target of the last "blocked" line
    ObjectGuid refused;                 // the target of the last "refused charge" line, cleared when not cut
    std::vector<IdlePackRules::Point> leg;  // the leg a checked approach started, empty when none is running
    std::vector<EncounterHelpers::SavedMinionStance> heldPets;  // the stances a held pet gets back
    uint32 petRead = 0;          // when the pet was last looked at, 0 for never
    bool petCommanded = false;   // the pet was under "pet attack" then ...
    ObjectGuid commandedVictim;  // ... and this was its victim when that was first seen
};

// Keeps a bot's own combat moves out of the range from which idle creatures attack, in trash fights in instances.
// Everything answers "safe" at once outside such a fight. The rules are in IdlePackRules.h.
namespace IdlePacks
{
// The target is out of the bot's reach and an idle pack cuts the route there. Not for an ordered target.
bool IsBlocked(PlayerbotAI* botAI, Unit* target);
// `choose` picks as it did before the pack check. The first pick that is not blocked is the answer.
Unit* FirstFree(PlayerbotAI* botAI, GuidSet exclusions, std::function<Unit*(GuidSet const&)> const& choose);
// The straight step from the bot to a point stays out of idle packs.
bool IsStepSafe(PlayerbotAI* botAI, Unit* target, float x, float y, float z);
// Cuts the path to the part that is safe. False when too little of it is left to walk.
bool CutToSafe(PlayerbotAI* botAI, Unit* target, Movement::PointsArray& path);
// True when a way round governs a tank's approach to a loose mob. `leg` is the walk to make now, empty when he has to
// hold. False leaves the direct route.
bool NextDetourLeg(PlayerbotAI* botAI, Unit* target, Movement::PointsArray& leg);
// Notes the leg a checked approach has just started, so that it can be stopped when a pack comes over it.
void NoteLeg(PlayerbotAI* botAI, Unit* target, Movement::PointsArray const& leg);
// Stops the bot's own approach leg when what is left of it is no longer safe: never another combat move. True when
// it stopped. Only a point leg, never a follow.
bool StopUnsafeLeg(PlayerbotAI* botAI, Unit* target);
// The straight line from the bot to the target is not safe.
bool PullsOnLine(PlayerbotAI* botAI, Unit* target);
// An idle pack cuts the bot's walk to a corpse, chest or node, in a fight or not.
bool IsLootBlocked(PlayerbotAI* botAI, WorldObject* object);
// A player's "pet attack": the pet goes to this target whatever stands in the way.
void NotePetOrder(PlayerbotAI* botAI, Unit* target);
// Calls the pet back and holds it passive while an idle pack cuts its way, and gives the stance back after.
void GuardPet(PlayerbotAI* botAI);
}  // namespace IdlePacks

#endif
