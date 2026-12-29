/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Aq20Utils.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "InstanceScript.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "ThreatManager.h"
#include "Timer.h"
#include <algorithm>
#include <functional>
#include <list>
#include <mutex>
#include <unordered_map>

uint32 const OSSIRIAN_BUFF = 25176;
uint32 const OSSIRIAN_DEBUFFS[] = {25177, 25178, 25180, 25181, 25183};
uint32 const OSSIRIAN_CRYSTAL_GO_ENTRY = 180619;

namespace
{
// The highest threats of the living tanks. A tank who is alone counts as second as well.
struct TankThreat
{
    bool isAlive = false;
    float best = 0.0f;
    float second = 0.0f;
    // Mean threat of the living bots who are neither tank nor healer.
    float dpsAverage = 0.0f;
};

struct RaidState
{
    ObjectGuid crystal;
    uint32 crystalCheckedAt = 0;
    // Crystals in use at the last scan, each with when it was first seen so.
    std::unordered_map<ObjectGuid, uint32> inUseSince;
    TankThreat tankThreat;
    uint32 threatCheckedAt = 0;
};

// One per instance (his GUID is the same in every instance), read by every bot of the raid. Maps update on different
// threads.
std::mutex raidStateMutex;
std::unordered_map<uint32, RaidState> raidStates;
size_t const RAID_STATES_MAX = 8;
uint32 const RAID_STATE_EXPIRY_MS = 60000;

// The crystal the raid must walk to now, whoever walks.
GameObject* GetRaidCrystal(Player* bot, Unit* ossirian)
{
    if (!ossirian || !ossirian->IsInCombat())
        return nullptr;

    bool const strength = RaidAq20Utils::IsOssirianBuffActive(ossirian);
    int32 const weakness = RaidAq20Utils::GetOssirianDebuffTimeRemaining(ossirian);
    if (!strength && weakness == OSSIRIAN_NO_WEAKNESS_MS)
        return nullptr;

    GameObject* crystal = RaidAq20Utils::GetNearestCrystal(ossirian);
    if (!crystal)
        return nullptr;

    // While the cast runs the tanks stay with him by the crystal, so he is not pulled out before it lands.
    if (crystal->HasGameObjectFlag(GO_FLAG_IN_USE) &&
        !(PlayerbotAI::IsTank(bot) && (strength || weakness <= OSSIRIAN_CRYSTAL_CAST_MS)))
        return nullptr;

    if (strength)
        return crystal;

    float const speed = std::min(bot->GetSpeed(MOVE_RUN), ossirian->GetSpeed(MOVE_RUN));
    float const walkDist =
        std::max(bot->GetExactDist(crystal), ossirian->GetExactDist(crystal) - OSSIRIAN_CRYSTAL_CLICK_RANGE);
    float const walkMs = IN_MILLISECONDS * walkDist / speed;
    return weakness < walkMs + OSSIRIAN_CRYSTAL_CAST_MS + OSSIRIAN_WALK_MARGIN_MS ? crystal : nullptr;
}

TankThreat GetTankThreat(Group* group, Unit* ossirian)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> lock(raidStateMutex);
    RaidState& state = raidStates[ossirian->GetInstanceId()];
    if (getMSTimeDiff(state.threatCheckedAt, now) < OSSIRIAN_THREAT_RECHECK_MS)
        return state.tankThreat;

    std::vector<float> threats;
    float dpsThreat = 0.0f;
    uint32 dpsBots = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(ossirian))
            continue;

        if (PlayerbotAI::IsTank(member))
            threats.push_back(ossirian->GetThreatMgr().GetThreat(member));
        else if (GET_PLAYERBOT_AI(member) && !PlayerbotAI::IsHeal(member))
        {
            dpsThreat += ossirian->GetThreatMgr().GetThreat(member);
            ++dpsBots;
        }
    }
    std::sort(threats.begin(), threats.end(), std::greater<float>());

    state.tankThreat = TankThreat();
    if (!threats.empty())
        state.tankThreat = {true, threats.front(), threats.size() > 1 ? threats[1] : threats.front(),
                           dpsBots ? dpsThreat / dpsBots : 0.0f};
    state.threatCheckedAt = now;
    return state.tankThreat;
}

// Notes which crystals are in use and since when. A note from before the longest use is from an earlier one.
void ScanCrystals(RaidState& state, std::list<GameObject*> const& crystals, uint32 now)
{
    bool const carry = getMSTimeDiff(state.crystalCheckedAt, now) <= OSSIRIAN_CRYSTAL_IN_USE_MS;
    std::unordered_map<ObjectGuid, uint32> inUseSince;
    for (GameObject* crystal : crystals)
    {
        if (!crystal->isSpawned() || !crystal->HasGameObjectFlag(GO_FLAG_IN_USE))
            continue;

        auto const noted = state.inUseSince.find(crystal->GetGUID());
        inUseSince[crystal->GetGUID()] = carry && noted != state.inUseSince.end() ? noted->second : now;
    }
    state.inUseSince = std::move(inUseSince);
}

// A clicked crystal stays in use for 8 s, but its cast ends after 5 s and leaves Strength up when it misses him.
bool IsSpentCrystal(RaidState const& state, Unit* ossirian, GameObject* crystal, uint32 now)
{
    auto const noted = state.inUseSince.find(crystal->GetGUID());
    return noted != state.inUseSince.end() && RaidAq20Utils::IsOssirianBuffActive(ossirian) &&
           getMSTimeDiff(noted->second, now) > OSSIRIAN_CRYSTAL_CAST_MS + OSSIRIAN_CRYSTAL_RECHECK_MS;
}

GameObject* FindNearestUsableCrystal(RaidState& state, Unit* ossirian, uint32 now)
{
    std::list<GameObject*> crystals;
    ossirian->GetGameObjectListWithEntryInGrid(crystals, OSSIRIAN_CRYSTAL_GO_ENTRY, OSSIRIAN_CRYSTAL_SEARCH_RANGE);
    ScanCrystals(state, crystals, now);

    GameObject* nearest = nullptr;
    for (GameObject* crystal : crystals)
    {
        if (crystal->isSpawned() && !IsSpentCrystal(state, ossirian, crystal, now) &&
            (!nearest || ossirian->GetExactDist(crystal) < ossirian->GetExactDist(nearest)))
            nearest = crystal;
    }
    return nearest;
}

bool CanEndStrength(Unit* ossirian)
{
    return RaidAq20Utils::IsOssirianBuffActive(ossirian) && RaidAq20Utils::GetNearestCrystal(ossirian);
}
}  // namespace

bool RaidAq20Utils::IsOssirianBuffActive(Unit* ossirian)
{
    return ossirian && ossirian->HasAura(OSSIRIAN_BUFF);
}

int32 RaidAq20Utils::GetOssirianDebuffTimeRemaining(Unit* ossirian)
{
    int32 retVal = OSSIRIAN_NO_WEAKNESS_MS;
    if (ossirian)
    {
        for (uint32 debuff : OSSIRIAN_DEBUFFS)
        {
            if (AuraApplication* auraApplication = ossirian->GetAuraApplication(debuff))
            {
                if (Aura* aura = auraApplication->GetBase())
                {
                    int32 duration = aura->GetDuration();
                    if (retVal > duration)
                        retVal = duration;
                }
            }
        }
    }
    return retVal;
}

Unit* RaidAq20Utils::GetOssirian(Player* bot)
{
    InstanceScript* instance = bot->GetInstanceScript();
    return instance ? instance->GetCreature(static_cast<uint32>(Aq20Encounter::Ossirian)) : nullptr;
}

GameObject* RaidAq20Utils::GetNearestCrystal(Unit* ossirian)
{
    if (!ossirian)
        return nullptr;

    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> lock(raidStateMutex);
    if (raidStates.size() > RAID_STATES_MAX)
        std::erase_if(raidStates, [now](auto const& entry) {
            return getMSTimeDiff(entry.second.crystalCheckedAt, now) > RAID_STATE_EXPIRY_MS;
        });

    // A choice nobody has read for a minute belongs to an earlier pull.
    RaidState& state = raidStates[ossirian->GetInstanceId()];
    if (getMSTimeDiff(state.crystalCheckedAt, now) > RAID_STATE_EXPIRY_MS)
        state = RaidState();

    GameObject* crystal = state.crystal ? ossirian->GetMap()->GetGameObject(state.crystal) : nullptr;
    if (crystal && !crystal->isSpawned())
        crystal = nullptr;

    if (!crystal || getMSTimeDiff(state.crystalCheckedAt, now) >= OSSIRIAN_CRYSTAL_RECHECK_MS)
    {
        GameObject* nearest = FindNearestUsableCrystal(state, ossirian, now);
        if (!crystal || IsSpentCrystal(state, ossirian, crystal, now) ||
            (nearest && ossirian->GetExactDist(nearest) + OSSIRIAN_CRYSTAL_SWITCH_MARGIN <
                            ossirian->GetExactDist(crystal)))
            crystal = nearest;

        state.crystal = crystal ? crystal->GetGUID() : ObjectGuid::Empty;
        state.crystalCheckedAt = now;
    }

    return crystal;
}

GameObject* RaidAq20Utils::GetCrystalToReach(Player* bot, Unit* ossirian)
{
    GameObject* crystal = GetRaidCrystal(bot, ossirian);
    if (!crystal || !PlayerbotAI::IsHeal(bot) || ossirian->GetVictim() == bot ||
        ossirian->GetExactDist(crystal) <= OSSIRIAN_CRYSTAL_CLICK_RANGE)
        return crystal;

    bool const isLeftBehind = bot->GetExactDist(ossirian) > OSSIRIAN_HEALER_FOLLOW_RANGE &&
                              bot->GetExactDist(crystal) > ossirian->GetExactDist(crystal);
    return isLeftBehind ? crystal : nullptr;
}

bool RaidAq20Utils::IsHoldingForCrystal(Player* bot, Unit* ossirian)
{
    GameObject* crystal = GetRaidCrystal(bot, ossirian);
    return crystal && ossirian->GetExactDist(crystal) > OSSIRIAN_CRYSTAL_CLICK_RANGE;
}

bool RaidAq20Utils::IsHoldingAttack(Player* bot, Unit* ossirian)
{
    Group* group = bot->GetGroup();
    if (!ossirian || !group || PlayerbotAI::IsTank(bot))
        return false;

    TankThreat const tanks = GetTankThreat(group, ossirian);
    if (!tanks.isAlive)
        return false;

    if (CanEndStrength(ossirian))
        return true;

    float const threat = ossirian->GetThreatMgr().GetThreat(bot);
    // The core ranks a tank stunned by Enveloping Winds below everyone else; his threat stays, so the best tank's
    // lead does not hold. Whoever is at or below the bots' average may attack.
    return threat + OSSIRIAN_ATTACK_THREAT_LEAD > tanks.second && threat > tanks.dpsAverage;
}

bool RaidAq20Utils::IsHoldingHeal(Player* bot, Unit* ossirian)
{
    Group* group = bot->GetGroup();
    if (!group || PlayerbotAI::IsTank(bot) || !CanEndStrength(ossirian))
        return false;

    TankThreat const tanks = GetTankThreat(group, ossirian);
    return tanks.isAlive && tanks.best - ossirian->GetThreatMgr().GetThreat(bot) < OSSIRIAN_HEAL_THREAT_LEAD;
}

Unit* RaidAq20Utils::GetMoam(Player* bot)
{
    // The instance script keeps Moam's guid only: GetCreature() does not find him.
    InstanceScript* instance = bot->GetInstanceScript();
    return instance ? ObjectAccessor::GetUnit(*bot, instance->GetGuidData(static_cast<uint32>(Aq20Encounter::Moam)))
                    : nullptr;
}

Player* RaidAq20Utils::GetMoamShieldTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    SpellInfo const* shield = sSpellMgr->GetSpellInfo(
        botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "power word: shield")->Get());
    if (!group || !shield)
        return nullptr;

    std::vector<Player*> targets;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        // CanCastSpell() accepts a target out of range, which would then be picked again every tick.
        if (member && member->IsAlive() && member->IsInMap(bot) && member->GetHealth() <= MOAM_ERUPTION_MAX_DAMAGE &&
            bot->IsWithinCombatRange(member, bot->GetSpellMaxRangeForTarget(member, shield)) &&
            !botAI->HasAura("weakened soul", member) && !botAI->HasAura("power word: shield", member))
            targets.push_back(member);
    }
    std::sort(targets.begin(), targets.end(),
              [](Player* a, Player* b) { return a->GetHealth() < b->GetHealth(); });
    for (Player* target : targets)
        if (botAI->CanCastSpell("power word: shield", target))
            return target;
    return nullptr;
}

bool RaidAq20Utils::IsInEncounter(Player* bot, Aq20Encounter encounter)
{
    return EncounterHelpers::IsBossInProgress(bot, AQ20_MAP_ID, static_cast<uint32>(encounter));
}

std::vector<Position> RaidAq20Utils::GetSandTraps(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    std::vector<Position> traps;
    GuidVector const& guids = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest trap with damage")->RefGet();
    for (ObjectGuid guid : guids)
    {
        GameObject* go = botAI->GetGameObject(guid);
        if (go && go->GetEntry() == KURINNAXX_SAND_TRAP_GO_ENTRY && go->isSpawned())
            traps.push_back(go->GetPosition());
    }
    std::sort(traps.begin(), traps.end(), [bot](Position const& a, Position const& b) {
        return bot->GetExactDist2d(a) < bot->GetExactDist2d(b);
    });
    return traps;
}

Creature* RaidAq20Utils::GetLarva(Player* bot)
{
    std::list<Creature*> larvae;
    bot->GetCreatureListWithEntryInGrid(larvae, AYAMISS_LARVA_ENTRY, AYAMISS_LARVA_SEARCH_RANGE);

    Creature* walking = nullptr;
    Creature* arrived = nullptr;
    for (Creature* larva : larvae)
    {
        if (!larva->IsAlive() || !bot->IsWithinLOSInMap(larva))
            continue;

        float const dist = larva->GetExactDist2d(AYAMISS_ALTAR_X, AYAMISS_ALTAR_Y);
        Creature*& best = dist > AYAMISS_ALTAR_ARRIVED_DIST ? walking : arrived;
        if (!best || dist < best->GetExactDist2d(AYAMISS_ALTAR_X, AYAMISS_ALTAR_Y))
            best = larva;
    }
    return walking ? walking : arrived;
}
