/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RUNOUTSHARED_H
#define PLAYERBOTS_RUNOUTSHARED_H

#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"

class Player;
class Unit;

namespace RunOut
{
constexpr uint32 NPC_HEROD = 3975;
constexpr uint32 NPC_ARCANIST_DOAN = 6487;
constexpr uint32 NPC_REND_BLACKHAND = 10429;
constexpr uint32 NPC_PRINCE_TORTHELDRIN = 11486;

constexpr uint32 SPELL_HEROD_WHIRLWIND = 8989;
constexpr uint32 SPELL_DETONATION = 9435;
// Other bosses cast it too (Mandokir, Drek'Thar, Galvangar), so the creature is part of every row.
constexpr uint32 SPELL_WHIRLWIND = 13736;

constexpr float REACH_MARGIN = 1.5f;
constexpr float SPOT_EXTRA_DISTANCE = 3.5f;
constexpr float HOLD_EXTRA_DISTANCE = 5.0f;
constexpr uint32 CASTER_SCAN_INTERVAL = 1000;
constexpr uint32 SPOT_MAX_AGE = 5000;
constexpr uint32 SEARCH_COOLDOWN = 750;

struct Attack
{
    uint32 creature;
    uint32 spell;
    float radius;
    bool tankHolds;
};

inline constexpr Attack ATTACKS[] = {
    {NPC_HEROD, SPELL_HEROD_WHIRLWIND, 8.0f, true},
    {NPC_REND_BLACKHAND, SPELL_WHIRLWIND, 8.0f, true},
    {NPC_PRINCE_TORTHELDRIN, SPELL_WHIRLWIND, 8.0f, true},
    {NPC_ARCANIST_DOAN, SPELL_DETONATION, 30.0f, false}};

struct Danger
{
    Unit* caster = nullptr;
    Attack const* attack = nullptr;
};

bool IsRunOutCreature(uint32 entry);

// The caster, only while it is alive and in the attack's spell.
Danger GetDanger(Player* bot, ObjectGuid caster);

// Within the attack's range and in its line of sight.
bool IsSpotInReach(Danger const& danger, Player* bot, Position const& spot, float margin);

// The tank holding a Whirlwind boss stays; everyone else leaves.
bool ShouldLeave(Player* bot, Danger const& danger);
}

#endif
