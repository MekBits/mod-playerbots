/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ20UTILS_H
#define PLAYERBOTS_AQ20UTILS_H

#include "GameObject.h"
#include "Unit.h"
#include <vector>

class Creature;
class Player;
class PlayerbotAI;

inline constexpr uint32 AQ20_MAP_ID = 509;

// Values match the DATA_* ids in the core's ruins_of_ahnqiraj.h.
enum class Aq20Encounter : uint32
{
    Kurinnaxx = 0,
    Moam = 2,
    Ayamiss = 4,
    Ossirian = 5,
};

inline constexpr uint32 KURINNAXX_SAND_TRAP_GO_ENTRY = 180647;
inline constexpr float KURINNAXX_SAND_TRAP_RADIUS = 8.0f;
// The trigger fires this far outside the radius, so the bot is out before the trap goes off.
inline constexpr float KURINNAXX_SAND_TRAP_MARGIN = 1.0f;

// Arcane Eruption (25672) hits for up to this: a member with more health lives without a shield.
inline constexpr uint32 MOAM_ERUPTION_MAX_DAMAGE = 3940;
// His mana fills from here in roughly 6-14 s, the time the priests have to shield.
inline constexpr float MOAM_SHIELD_MANA_PCT = 45.0f;

inline constexpr uint32 AYAMISS_LARVA_ENTRY = 15555;
inline constexpr float AYAMISS_LARVA_SEARCH_RANGE = 45.0f;
// Ayamiss's altar, as AltarPos in boss_ayamiss.cpp.
inline constexpr float AYAMISS_ALTAR_X = -9717.18f;
inline constexpr float AYAMISS_ALTAR_Y = 1517.72f;
// A larva closer to the altar than this has arrived, and its victim is dead.
inline constexpr float AYAMISS_ALTAR_ARRIVED_DIST = 3.0f;

// GetOssirianDebuffTimeRemaining gives this when no Weakness is on him.
inline constexpr int32 OSSIRIAN_NO_WEAKNESS_MS = 0xffffff;
// The crystal's cast: it must start this long before Strength returns, and the boss must still be near at the end.
inline constexpr int32 OSSIRIAN_CRYSTAL_CAST_MS = 5000;
// Lead on top of walk and cast: his victim walks slower than planned (10 s), and a tank stunned on the way by
// Enveloping Winds draws him back when it ends (10 s).
inline constexpr int32 OSSIRIAN_WALK_MARGIN_MS = 20000;
// Boss centre to crystal for the click, the hold, the healers and the walk time. Weakness reaches 30 yd to his
// centre, and his combat reach (12.5) is not counted.
inline constexpr float OSSIRIAN_CRYSTAL_CLICK_RANGE = 25.0f;
// The twelve crystal spots lie in a room about 270 yd across.
inline constexpr float OSSIRIAN_CRYSTAL_SEARCH_RANGE = 300.0f;
// The raid keeps its crystal unless another is this much nearer to him.
inline constexpr float OSSIRIAN_CRYSTAL_SWITCH_MARGIN = 30.0f;
inline constexpr uint32 OSSIRIAN_CRYSTAL_RECHECK_MS = 500;
// The core clears a clicked crystal's "in use" after this long.
inline constexpr uint32 OSSIRIAN_CRYSTAL_IN_USE_MS = 8000;
// A healer behind him on the way follows from this distance.
inline constexpr float OSSIRIAN_HEALER_FOLLOW_RANGE = 30.0f;
inline constexpr uint32 OSSIRIAN_THREAT_RECHECK_MS = 500;
// While Strength is up a heal waits until the best tank leads the healer by this much.
inline constexpr float OSSIRIAN_HEAL_THREAT_LEAD = 1500.0f;
// Room below the second tank for the bot's next hit and its dots.
inline constexpr float OSSIRIAN_ATTACK_THREAT_LEAD = 3500.0f;

class RaidAq20Utils
{
public:
    static bool IsOssirianBuffActive(Unit* ossirian);
    static int32 GetOssirianDebuffTimeRemaining(Unit* ossirian);
    // From the instance script: the threat list "find target" reads misses a bot that never got threat on him.
    static Unit* GetOssirian(Player* bot);
    // The crystal chosen for the raid and shared by all bots of the instance, also while its cast runs; null when none
    // is in reach.
    static GameObject* GetNearestCrystal(Unit* ossirian);
    // The crystal this bot must walk to now, else null: Strength is on him, or his Weakness ends too soon for the walk
    // and the cast. Until he is near it, a healer who is not his victim only follows when left behind. While the cast
    // runs only tanks have one.
    static GameObject* GetCrystalToReach(Player* bot, Unit* ossirian);
    // The raid walks to a crystal and he is not yet near it, so no pet may keep him away from it. Unlike
    // GetCrystalToReach, it holds the pets of a healer who stays behind too.
    static bool IsHoldingForCrystal(Player* bot, Unit* ossirian);
    // The bot must not attack him: always while Strength is up and a crystal can end it, else while its threat is near
    // the second tank's and above the average of the living DPS bots. Never a tank, nor with no tank alive.
    static bool IsHoldingAttack(Player* bot, Unit* ossirian);
    // While Strength is up the bot must not heal until the best tank's lead covers the threat of a heal.
    static bool IsHoldingHeal(Player* bot, Unit* ossirian);
    static bool IsInEncounter(Player* bot, Aq20Encounter encounter);
    static Unit* GetMoam(Player* bot);
    // The living raid member with the least health who would not live through Arcane Eruption, has no shield and
    // can get one from this bot now.
    static Player* GetMoamShieldTarget(PlayerbotAI* botAI);
    // Sand traps the bot can see, nearest to the bot first.
    static std::vector<Position> GetSandTraps(PlayerbotAI* botAI);
    // The walking larva nearest the altar; an arrived one only when none walks.
    static Creature* GetLarva(Player* bot);
};

#endif
