/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZGHELPERS_H
#define PLAYERBOTS_ZGHELPERS_H

#include "Define.h"
#include "Position.h"
#include <vector>

class Player;
class Unit;

namespace ZulGurubHelpers
{
constexpr uint32 ZG_MAP_ID = 309;

// Boss ids from zulgurub.h.
enum class ZulGurubBosses : uint32
{
    DATA_VENOXIS = 1,
    DATA_THEKAL = 4,
    DATA_MANDOKIR = 6,
    DATA_JINDO = 7,
};

// Instance data ids of Thekal's two zealots.
constexpr uint32 DATA_LORKHAN = 10;
constexpr uint32 DATA_ZATH = 11;

enum class ZulGurubSpells : uint32
{
    // Hakkar
    SPELL_POISONOUS_BLOOD = 24321,

    // High Priest Thekal
    SPELL_TIGER_FORM = 24169,

    // Bloodlord Mandokir
    SPELL_THREATENING_GAZE = 24314,

    // Jin'do the Hexxer
    SPELL_DELUSIONS_OF_JINDO = 24306,
};

enum class ZulGurubNpcs : uint32
{
    // High Priest Thekal
    NPC_HIGH_PRIEST_THEKAL = 14509,
    NPC_ZEALOT_LORKHAN     = 11347,
    NPC_ZEALOT_ZATH        = 11348,

    // Jin'do the Hexxer
    NPC_BRAIN_WASH_TOTEM = 15112,
    NPC_POWERFUL_HEALING_WARD = 14987,
};

// A member that goes down is restored to full health 10 s later (a zealot's death also restores Thekal) unless
// all three are down by then, so each is held at the floor until all three are there. The raid finishes the three
// floors inside that window.
constexpr float THEKAL_TRIO_FLOOR_PCT = 20.0f;
// Damage over time starts no later than here, so that what it still deals fits above the floor.
constexpr float THEKAL_TRIO_STOP_PCT = 40.0f;

// Thekal's first phase as the bots play it. All empty outside it, and once every standing member is at the floor.
struct ThekalTrio
{
    std::vector<Unit*> above;  // standing above the floor
    std::vector<Unit*> held;   // standing at or below the floor while another is above it
    std::vector<Unit*> low;    // standing at or below the stop line while any member is above the floor

    bool IsHeld(Unit const* unit) const;
    bool IsLow(Unit const* unit) const;
};

ThekalTrio GetThekalTrio(Player* bot);

// Mandokir charges the gazed player if they cause him any threat from the start of his Threatening Gaze cast until
// the aura ends.
bool IsGazedByMandokir(Player* bot);

constexpr float JINDO_TOTEM_SEARCH_RADIUS = 75.0f;

// A totem or ward has no threat list, so no bot attacks it unless it carries the skull. Returns the unit that should
// get the skull now, totem before ward, or null when the skull is already right.
Unit* FindJindoSkullTarget(Player* bot);

// Venoxis while he is in troll form, the only form that casts Holy Wrath, or null.
Unit* FindTrollFormVenoxis(Player* bot);

// Where the bot has to go against Venoxis' Holy Wrath, or null. In troll form it chains from the tank to anyone within
// about 13 yd of the last one hit: the main tank holds him at one side of the room, ranged and healers stand at the other.
Position const* FindVenoxisWrathSpot(Player* bot);
}  // namespace ZulGurubHelpers

#endif
