/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXBOSSHELPER_H
#define PLAYERBOTS_NAXXBOSSHELPER_H

#include "AiObject.h"
#include "EventMap.h"
#include "GameObject.h"
#include "Group.h"
#include "Log.h"
#include "NamedObjectContext.h"
#include "NaxxSpellIds.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "Timer.h"
#include <array>
#include <cmath>
#include <list>
#include <string>

class Aura;

const uint32 NAXX_MAP_ID = 533;

// mod-individual-progression runs its 40-man Naxxramas as 10-man heroic, a difficulty WotLK Naxxramas does not have.
inline bool IsNaxx40(Player const* bot)
{
    Map const* map = bot->FindMap();
    return map && map->GetId() == NAXX_MAP_ID && map->GetDifficulty() == RAID_DIFFICULTY_10MAN_HEROIC;
}

template <class BossAiType>
class GenericBossHelper : public AiObject
{
public:
    GenericBossHelper(PlayerbotAI* botAI, std::string name) : AiObject(botAI), _name(name) {}
    virtual bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            _unit = nullptr;

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            _unit = nullptr;

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", _name);
            if (!_unit)
                return false;

            _target = _unit->ToCreature();
            if (!_target)
                return false;

            _ai = dynamic_cast<BossAiType*>(_target->GetAI());
            if (!_ai)
                return false;

            _event_map = &_ai->events;
            if (!_event_map)
                return false;
        }
        if (!_event_map)
            return false;

        _timer = getMSTime();
        return true;
    }
    virtual void Reset()
    {
        _unit = nullptr;
        _target = nullptr;
        _ai = nullptr;
        _event_map = nullptr;
        _timer = 0;
    }

protected:
    std::string _name;
    Unit* _unit = nullptr;
    Creature* _target = nullptr;
    BossAiType* _ai = nullptr;
    EventMap* _event_map = nullptr;
    uint32 _timer = 0;
};

// The helpers below live in triggers and actions, which outlive the instance of the boss.
// They keep the GUID of the boss. The pointer is valid only in the tick in which UpdateBossAI() found it.

// Heigan the Unclean ("safety dance").
//
// Everything here is derived from observable state only; the core boss script (boss_heigan.cpp) is not touched.
// The fight is fully periodic:
//   * slow dance (starts on pull, 90s): eruptions at 15s then every 10s (8 eruptions);
//   * fast dance (45s): Heigan teleports onto his platform and channels Plague Cloud (29350, 45s aura, 1s after
//     the teleport), eruptions at 7s then every 4s (10 eruptions); then back to the slow dance.
// The eruption itself is cast by the floor gameobjects (never by the boss), so it cannot be seen as a boss cast;
// instead the safe spot is computed from the phase clock. In each phase the safe section walks
// waypoint 0 -> 1 -> 2 -> 3 -> 2 -> 1 -> 0 -> ... (the core's sections 3,2,1,0,1,2,3,...).
// The phase clock is exact during the fast dance (Plague Cloud remaining duration) and derived from that for the
// following slow dances; only the very first slow dance is anchored on the moment the raid saw the pull.
// The clock is shared between all bots fighting the same Heigan so a bot that died and got resurrected mid-fight
// (or joined late) picks the schedule up again.
class HeiganBossHelper : public AiObject
{
public:
    static constexpr uint32 WaypointCount = 4;
    // Section centres, index 0 is the section that is safe at the first eruption of every phase.
    static constexpr std::array<float, WaypointCount> WaypointX = {2794.88f, 2775.49f, 2762.30f, 2755.99f};
    static constexpr std::array<float, WaypointCount> WaypointY = {-3668.12f, -3674.43f, -3684.59f, -3703.96f};
    // Heigan's platform: ranged/healers stand here during the slow dance, nobody may be near it during the fast one.
    static constexpr float PlatformX = 2794.26f;
    static constexpr float PlatformY = -3706.67f;
    static constexpr float PlatformZ = 276.54f;
    static constexpr float PlatformRadius = 10.0f;

    static constexpr uint32 SlowFirstEruptionMs = 15000;
    static constexpr uint32 SlowEruptionIntervalMs = 10000;
    static constexpr uint32 SlowEruptionCount = 8;
    static constexpr uint32 SlowPhaseDurationMs = 90000;
    static constexpr uint32 FastFirstEruptionMs = 7000;
    static constexpr uint32 FastEruptionIntervalMs = 4000;
    static constexpr uint32 FastEruptionCount = 10;
    static constexpr uint32 FastPhaseDurationMs = 45000;
    static constexpr uint32 PlagueCloudDelayMs = 1000;    // Plague Cloud is cast 1s after the teleport
    // Do not leave the current safe spot until this long after the computed eruption time (scheduler jitter).
    static constexpr uint32 EruptionSafetyMarginMs = 300;
    static constexpr float SafeSpotTolerance = 4.0f;

    struct FightState
    {
        bool fastPhase = false;
        uint32 phaseStartMs = 0;
        bool exact = false;   // phaseStartMs derived from the Plague Cloud aura (directly or via the phase length)
        uint32 lastSeenMs = 0;
    };

    explicit HeiganBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}

    // Finds Heigan and refreshes the shared fight clock. False when the bot is not fighting Heigan.
    bool UpdateBossAI();
    Unit* GetBoss() const { return _unit; }
    bool IsFastPhase() const { return _fastPhase; }
    uint32 GetPhaseElapsedMs() const { return _phaseElapsedMs; }
    // Number of eruptions of the current phase that already happened (safety margin applied).
    uint32 GetEruptionIndex() const;
    // Waypoint (0..3) the bot has to stand at right now.
    uint32 GetSafeWaypoint() const;
    uint32 GetMsUntilNextEruption() const;
    bool IsAtWaypoint(uint32 index, float tolerance = SafeSpotTolerance) const;
    // Ranged bots wait on the platform during the slow dance until its last eruption is over, then head to the
    // first fast-dance spot.
    bool ShouldRangedHoldPlatform() const { return !_fastPhase && GetEruptionIndex() < SlowEruptionCount; }
    // Melee always dance, ranged only during the fast dance. A main tank without aggro is free to go get it.
    bool ShouldDance();
    // Safe to stand still (e.g. cast) for the given time without missing the next move.
    bool CanStandStillFor(uint32 ms);

private:
    void Reset()
    {
        _unit = nullptr;
        _unitGuid.Clear();
        _fastPhase = false;
        _phaseElapsedMs = 0;
    }

    // Decide from the boss state whether the fast dance is on right now.
    bool DetectFastPhase(FightState const& state, bool plagueCloudUp, bool idleOnPlatform, bool firstObservation,
                         uint32 elapsed) const;
    // Move the shared clock to the phase we just observed.
    static void UpdateFightState(FightState& state, bool fast, Aura const* plagueCloud, bool firstObservation,
                                 uint32 now);

    Unit* _unit = nullptr;
    ObjectGuid _unitGuid;
    bool _fastPhase = false;
    uint32 _phaseElapsedMs = 0;
};

class KelthuzadBossHelper : public AiObject
{
public:
    KelthuzadBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    const std::pair<float, float> center = {3716.19f, -5106.58f};
    const std::pair<float, float> tank_pos = {3709.19f, -5104.86f};
    const std::pair<float, float> assist_tank_pos = {3746.05f, -5112.74f};
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        _unit = botAI->GetUnit(_unitGuid);
        if (_unitGuid && (!_unit || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "kel'thuzad");

        _unitGuid = _unit ? _unit->GetGUID() : ObjectGuid::Empty;
        return _unit != nullptr;
    }
    bool IsPhaseOne() { return _unit && _unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE); }
    bool IsPhaseTwo() { return _unit && !_unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE); }
    Unit* GetAnyShadowFissure()
    {
        Unit* shadow_fissure = nullptr;
        GuidVector units = *context->GetValue<GuidVector>("nearest triggers");
        for (auto i = units.begin(); i != units.end(); i++)
        {
            Unit* unit = botAI->GetUnit(*i);
            if (!unit)
                continue;
            if (botAI->EqualLowercaseName(unit->GetName(), "shadow fissure"))
                shadow_fissure = unit;
        }
        return shadow_fissure;
    }

private:
    void Reset()
    {
        _unit = nullptr;
        _unitGuid.Clear();
    }

    Unit* _unit = nullptr;
    ObjectGuid _unitGuid;
};

class RazuviousBossHelper : public AiObject
{
public:
    RazuviousBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        _unit = botAI->GetUnit(_unitGuid);
        if (_unitGuid && (!_unit || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "instructor razuvious");

        _unitGuid = _unit ? _unit->GetGUID() : ObjectGuid::Empty;
        return _unit != nullptr;
    }

private:
    void Reset()
    {
        _unit = nullptr;
        _unitGuid.Clear();
    }

    Unit* _unit = nullptr;
    ObjectGuid _unitGuid;
};

class SapphironBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos = {3512.07f, -5274.06f};
    const std::pair<float, float> center = {3517.31f, -5253.74f};
    const float GENERIC_HEIGHT = 137.29f;
    // mod-individual-progression's 40-player fight: three Icebolts in each air phase
    static constexpr uint32 GO_ICE_BLOCK = 181247, SPELL_FROST_BREATH = 30101, ICEBOLTS = 3;
    static constexpr float BLOCK_REACH = 8.0f;
    SapphironBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        _unit = botAI->GetUnit(_unitGuid);
        if (_unitGuid && (!_unit || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "sapphiron");
            if (!_unit)
                return false;

            _unitGuid = _unit->GetGUID();
        }
        bool now_flying = _unit->IsFlying();
        if (_was_flying && !now_flying)
            _last_land_ms = getMSTime();

        _was_flying = now_flying;
        return true;
    }
    bool IsPhaseGround() { return _unit && !_unit->IsFlying(); }
    bool IsPhaseFlight() { return _unit && _unit->IsFlying(); }
    // Naxxramas 40: whom to hide behind, once the last Icebolt is cast. An Icebolt also hits everybody within 10 yd
    // of its target, so the raid stays spread until then. The breath measures its shelter from the frozen player,
    // alive or dead, who may stand a few yards from his block: the block appears where he was a moment later.
    WorldObject* GetCover()
    {
        if (!IsPhaseFlight() || !IsNaxx40(bot))
            return nullptr;

        std::list<GameObject*> blocks;
        bot->GetGameObjectListWithEntryInGrid(blocks, GO_ICE_BLOCK, 200.0f);
        uint32 const now = getMSTime();
        if (blocks.empty())
        {
            _firstBlockMs = 0;
            return nullptr;
        }

        // A helper is only asked in an air phase, so an old time is that of an earlier one.
        if (!_firstBlockMs || getMSTimeDiff(_firstBlockMs, now) > 30000)
            _firstBlockMs = now;

        // A block appears when the next Icebolt is cast, the last one a second before the breath. With fewer
        // targets there are fewer blocks; the breath then starts at most 4 s after the first block.
        Spell* spell = _unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        bool const breath = spell && spell->GetSpellInfo()->Id == SPELL_FROST_BREATH;
        if (blocks.size() < ICEBOLTS && !breath && getMSTimeDiff(_firstBlockMs, now) < 4000)
            return nullptr;

        WorldObject* nearest = nullptr;
        for (GameObject* block : blocks)
        {
            WorldObject* cover = FrozenAt(block);
            if (!nearest || bot->GetExactDist2d(cover) < bot->GetExactDist2d(nearest))
                nearest = cover;
        }

        return nearest;
    }
    // Naxxramas 40: his Cleave hits those beside the tank. True for a bot in front of him that he does not attack.
    bool IsInCleave()
    {
        if (!IsPhaseGround() || !IsNaxx40(bot) || _unit->GetVictim() == bot)
            return false;

        return _unit->IsWithinMeleeRange(bot, 8.0f) && _unit->HasInArc(float(M_PI), bot);
    }
    // The player frozen in this block, or the block when nobody is found: the nearest with the Icebolt on him, else
    // the nearest dead one, who has lost the aura.
    WorldObject* FrozenAt(GameObject* block)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return block;

        Player* frozen = nullptr;
        Player* dead = nullptr;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member->GetMap() != bot->GetMap() || member->GetExactDist2d(block) > BLOCK_REACH)
                continue;

            bool const iced = NaxxSpellIds::HasAnyAura(member, {NaxxSpellIds::Icebolt10, NaxxSpellIds::Icebolt25});
            if (!iced && member->IsAlive())
                continue;

            Player*& best = iced ? frozen : dead;
            if (!best || member->GetExactDist2d(block) < best->GetExactDist2d(block))
                best = member;
        }

        if (frozen)
            return frozen;

        return dead ? static_cast<WorldObject*>(dead) : block;
    }
    bool JustLanded()
    {
        if (!_last_land_ms)
            return false;

        return getMSTime() - _last_land_ms <= POSITION_TIME_AFTER_LANDED;
    }
    bool WaitForExplosion()
    {
        if (!IsPhaseFlight())
            return false;

        Group* group = bot->GetGroup();
        if (!group)
            return false;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member &&
                (NaxxSpellIds::HasAnyAura(member, {NaxxSpellIds::Icebolt10, NaxxSpellIds::Icebolt25}) ||
                 botAI->HasAura("icebolt", member, false, false, -1, true)))
            {
                return true;
            }
        }
        return false;
    }
    bool FindPosToAvoidChill(std::vector<float>& dest)
    {
        Aura* aura = NaxxSpellIds::GetAnyAura(bot, {NaxxSpellIds::Chill10, NaxxSpellIds::Chill25});
        if (!aura)
        {
            // Fallback to name for custom spell data.
            aura = botAI->GetAura("chill", bot);
        }
        if (!aura)
            return false;

        DynamicObject* dyn_obj = aura->GetDynobjOwner();
        if (!dyn_obj)
            return false;

        Unit* currentTarget = AI_VALUE(Unit*, "current target");
        float angle = 0;
        uint32 index = botAI->GetGroupSlotIndex(bot);
        if (currentTarget)
        {
            if (PlayerbotAI::IsRanged(bot))
            {
                if (bot->GetExactDist2d(currentTarget) <= 45.0f)
                    angle = bot->GetAngle(dyn_obj) - M_PI + (rand_norm() - 0.5) * M_PI / 2;
                else
                {
                    if (index % 2 == 0)
                        angle = bot->GetAngle(currentTarget) + M_PI / 2;
                    else
                        angle = bot->GetAngle(currentTarget) - M_PI / 2;
                }
            }
            else
            {
                if (index % 3 == 0)
                    angle = bot->GetAngle(currentTarget);
                else if (index % 3 == 1)
                    angle = bot->GetAngle(currentTarget) + M_PI / 2;
                else
                    angle = bot->GetAngle(currentTarget) - M_PI / 2;
            }
        }
        else
            angle = bot->GetAngle(dyn_obj) - M_PI + (rand_norm() - 0.5) * M_PI / 2;

        dest = {bot->GetPositionX() + cos(angle) * 5.0f, bot->GetPositionY() + sin(angle) * 5.0f, bot->GetPositionZ()};
        return true;
    }

private:
    void Reset()
    {
        _unit = nullptr;
        _unitGuid.Clear();
        _was_flying = false;
        _last_land_ms = 0;
    }

    const uint32 POSITION_TIME_AFTER_LANDED = 5000;
    Unit* _unit = nullptr;
    ObjectGuid _unitGuid;
    bool _was_flying = false;
    uint32 _last_land_ms = 0;
    uint32 _firstBlockMs = 0;
};

class GluthBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos25 = {3331.48f, -3109.06f};
    const std::pair<float, float> mainTankPos10 = {3278.29f, -3162.06f};
    const std::pair<float, float> beforeDecimatePos = {3267.34f, -3175.68f};
    const std::pair<float, float> leftSlowDownPos = {3290.68f, -3141.65f};
    const std::pair<float, float> rightSlowDownPos = {3300.78f, -3151.98f};
    const std::pair<float, float> rangedPos = {3301.45f, -3139.29f};
    const std::pair<float, float> healPos = {3303.09f, -3135.24f};

    const float decimatedZombiePct = 10.0f;
    GluthBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        _unit = botAI->GetUnit(_unitGuid);
        if (_unitGuid && (!_unit || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "gluth");
            if (!_unit)
                return false;

            _unitGuid = _unit->GetGUID();
        }
        if (_unit->IsInCombat())
        {
            if (_combat_start_ms == 0)
                _combat_start_ms = getMSTime();
        }
        else
            _combat_start_ms = 0;

        return true;
    }
    bool BeforeDecimate()
    {
        if (!_unit || !_unit->HasUnitState(UNIT_STATE_CASTING))
            return false;

        Spell* spell = _unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell)
            spell = _unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

        if (!spell)
            return false;

        SpellInfo const* info = spell->GetSpellInfo();
        if (!info)
            return false;

        if (NaxxSpellIds::MatchesAnySpellId(
                info, {NaxxSpellIds::Decimate10, NaxxSpellIds::Decimate25, NaxxSpellIds::Decimate25Alt}))
            return true;

        // Fallback to name for custom spell data.
        return info->SpellName[LOCALE_enUS] && botAI->EqualLowercaseName(info->SpellName[LOCALE_enUS], "decimate");
    }
    bool JustStartCombat() const { return _combat_start_ms != 0 && getMSTime() - _combat_start_ms < 10000; }
    bool IsZombieChow(Unit* unit) const { return unit && botAI->EqualLowercaseName(unit->GetName(), "zombie chow"); }

private:
    void Reset()
    {
        _unit = nullptr;
        _unitGuid.Clear();
        _combat_start_ms = 0;
    }

    Unit* _unit = nullptr;
    ObjectGuid _unitGuid;
    uint32 _combat_start_ms = 0;
};

class LoathebBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos = {2877.57f, -3967.00f};
    const std::pair<float, float> rangePos = {2896.96f, -3980.61f};
    LoathebBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        _unit = botAI->GetUnit(_unitGuid);
        if (_unitGuid && (!_unit || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "loatheb");

        _unitGuid = _unit ? _unit->GetGUID() : ObjectGuid::Empty;
        return _unit != nullptr;
    }

private:
    void Reset()
    {
        _unit = nullptr;
        _unitGuid.Clear();
    }

    Unit* _unit = nullptr;
    ObjectGuid _unitGuid;
};

class FourHorsemenBossHelper : public AiObject
{
public:
    const float posZ = 241.27f;
    const std::pair<float, float> attractPos[2] = {{2502.03f, -2910.90f},
                                                   {2484.61f, -2947.07f}};  // left (sir zeliek), right (lady blaumeux)
    FourHorsemenBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        else if (_combat_start_ms == 0)
            _combat_start_ms = getMSTime();

        _sir = botAI->GetUnit(_sirGuid);
        if (_sirGuid && (!_sir || !_sir->IsAlive()))
            Reset();

        if (!_sir)
        {
            _sir = AI_VALUE2(Unit*, "find target", "sir zeliek");
            if (!_sir)
                return false;

            _sirGuid = _sir->GetGUID();
        }
        _lady = AI_VALUE2(Unit*, "find target", "lady blaumeux");
        return true;
    }
    void Reset()
    {
        _sir = nullptr;
        _sirGuid.Clear();
        _lady = nullptr;
        _combat_start_ms = 0;
        posToGo = 0;
    }
    bool IsAttracter(Player* bot)
    {
        Difficulty diff = bot->GetRaidDifficulty();
        if (diff == RAID_DIFFICULTY_25MAN_NORMAL)
        {
            return PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || PlayerbotAI::IsAssistHealOfIndex(bot, 0) ||
                   PlayerbotAI::IsAssistHealOfIndex(bot, 1) || PlayerbotAI::IsAssistHealOfIndex(bot, 2);
        }
        return PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || PlayerbotAI::IsAssistHealOfIndex(bot, 0);
    }
    void CalculatePosToGo(Player* bot)
    {
        bool raid25 = bot->GetRaidDifficulty() == RAID_DIFFICULTY_25MAN_NORMAL;
        Unit* lady = _lady;
        if (!lady)
            posToGo = 0;
        else
        {
            uint32 elapsed_ms = _combat_start_ms ? getMSTime() - _combat_start_ms : 0;
            // Interval: 24s - 15s - 15s - ...
            posToGo = !(elapsed_ms <= 9000 || ((elapsed_ms - 9000) / 67500) % 2 == 0);
            if (PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || (raid25 && PlayerbotAI::IsAssistHealOfIndex(bot, 1)))
                posToGo = 1 - posToGo;
        }
    }
    std::pair<float, float> CurrentAttractPos()
    {
        bool raid25 = bot->GetRaidDifficulty() == RAID_DIFFICULTY_25MAN_NORMAL;
        float posX = attractPos[posToGo].first, posY = attractPos[posToGo].second;
        if (posToGo == 1)
        {
            float offset_x = 0.0f;
            float offset_y = 0.0f;
            float bias = 4.5f;
            if (raid25)
            {
                offset_x = -bias;
                offset_y = bias;
            }
            posX += offset_x;
            posY += offset_y;
        }
        return {posX, posY};
    }
    Unit* CurrentAttackTarget()
    {
        if (posToGo == 0)
            return _sir;

        return _lady;
    }

protected:
    Unit* _sir = nullptr;
    ObjectGuid _sirGuid;
    Unit* _lady = nullptr;
    uint32 _combat_start_ms = 0;
    int posToGo = 0;
};
class ThaddiusBossHelper : public AiObject
{
public:
    const std::pair<float, float> tankPosFeugen = {3522.94f, -3002.60f};
    const std::pair<float, float> tankPosStalagg = {3436.14f, -2919.98f};
    const std::pair<float, float> rangedPosFeugen = {3500.45f, -2997.92f};
    const std::pair<float, float> rangedPosStalagg = {3441.01f, -2942.04f};
    const float tankPosZ = 312.61f;
    ThaddiusBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        _unit = botAI->GetUnit(_unitGuid);
        if (_unitGuid && (!_unit || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "thaddius");
            if (!_unit)
                return false;

            _unitGuid = _unit->GetGUID();
        }
        feugen = AI_VALUE2(Unit*, "find target", "feugen");
        stalagg = AI_VALUE2(Unit*, "find target", "stalagg");
        return true;
    }
    // Stalagg and Feugen only feign death: they stay alive at 1 HP, flagged NOT_SELECTABLE, until
    // Thaddius' tesla overload finishes them off or ACTION_RESTORE revives them. Testing IsAlive()
    // alone would latch the pet phase on forever.
    static bool IsPetActive(Unit* pet) { return pet && pet->IsAlive() && !pet->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); }
    bool IsPhasePet() { return IsPetActive(feugen) || IsPetActive(stalagg); }
    bool IsPhaseTransition()
    {
        if (IsPhasePet())
            return false;

        return _unit && _unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
    }
    bool IsPhaseThaddius() { return !IsPhasePet() && !IsPhaseTransition(); }
    Unit* GetNearestPet()
    {
        Unit* unit = nullptr;
        if (IsPetActive(feugen))
            unit = feugen;

        if (IsPetActive(stalagg) &&
            (!IsPetActive(feugen) || bot->GetDistance(stalagg) < bot->GetDistance(feugen)))
            unit = stalagg;

        return unit;
    }
    // The pet this bot fights. In Naxxramas 40 the bots of each role take turns on the two platforms: they would
    // otherwise all go to the same one, and the pet left alone follows the raid off its platform, so its coil shocks
    // the raid.
    Unit* GetPet()
    {
        if (!IsNaxx40(bot))
            return GetNearestPet();

        // Magnetic Pull throws each tank to the other pet, which then holds on to it.
        if (PlayerbotAI::IsTank(bot))
        {
            for (Unit* pet : {feugen, stalagg})
            {
                Creature* creature = pet ? pet->ToCreature() : nullptr;
                if (creature && IsPetActive(pet) && pet->GetVictim() == bot &&
                    bot->GetExactDist2d(&creature->GetHomePosition()) < PLATFORM_RADIUS)
                    return pet;
            }
        }

        Unit* pet = IsFeugenSide() ? feugen : stalagg;
        return IsPetActive(pet) ? pet : nullptr;
    }
    // Naxxramas 40: a tank has this pet on its platform. Another tank that taunted it away would send the holder,
    // which Magnetic Pull may just have thrown here, back across the room.
    bool IsPetHeld(Unit* pet) const
    {
        Creature* creature = pet ? pet->ToCreature() : nullptr;
        Player* holder = creature && pet->GetVictim() ? pet->GetVictim()->ToPlayer() : nullptr;
        return holder && IsNaxx40(bot) && PlayerbotAI::IsTank(holder) &&
               holder->GetExactDist2d(&creature->GetHomePosition()) < PLATFORM_RADIUS;
    }
    // Naxxramas 40, before the pull: the spot on the other platform this bot waits at, once the player it follows
    // stands at one of them. The bots of the player's own side stay with the player.
    bool GetWaitingSpot(Position& spot)
    {
        if (bot->IsInCombat() || !bot->IsAlive() || !IsNaxx40(bot) || bot->GetExactDist2d(&ROOM) > 150.0f)
            return false;

        Player* lead = botAI->GetMaster();
        if (!lead || lead == bot || lead->GetMap() != bot->GetMap())
            return false;

        bool const leadAtFeugen = IsAtPlatform(lead, FEUGEN_HOME);
        if (!leadAtFeugen && !IsAtPlatform(lead, STALAGG_HOME))
            return false;

        if (IsFeugenSide() == leadAtFeugen || !PetsWait())
            return false;

        spot = leadAtFeugen ? STALAGG_WAIT : FEUGEN_WAIT;
        return true;
    }
    std::pair<float, float> PetPhaseGetPosForTank()
    {
        if (GetPet() == feugen)
            return tankPosFeugen;

        return tankPosStalagg;
    }
    std::pair<float, float> PetPhaseGetPosForRanged()
    {
        if (GetPet() == feugen)
            return rangedPosFeugen;

        return rangedPosStalagg;
    }

protected:
    // Every bot numbers the group's bots alike, by the member list. A dead bot keeps its number.
    bool IsFeugenSide() const
    {
        Group* group = bot->GetGroup();
        if (!group)
            return true;

        auto role = [](Player* player)
        { return PlayerbotAI::IsTank(player) ? 0 : PlayerbotAI::IsHeal(player) ? 1 : 2; };

        int const own = role(bot);
        uint32 index = 0;
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            if (slot.guid == bot->GetGUID())
                break;

            Player* member = ObjectAccessor::FindConnectedPlayer(slot.guid);
            if (member && GET_PLAYERBOT_AI(member) && role(member) == own)
                ++index;
        }

        return index % 2 == 0;
    }
    static bool IsAtPlatform(Player* player, Position const& home)
    {
        return player->GetExactDist2d(&home) < 50.0f && std::abs(player->GetPositionZ() - home.GetPositionZ()) < 8.0f;
    }
    // Both pets stand on their platforms, out of combat. The grid search is repeated once a second at most.
    bool PetsWait()
    {
        uint32 const now = getMSTime();
        if (_petsSearchedMs && getMSTimeDiff(_petsSearchedMs, now) < 1000)
            return _petsWait;

        _petsSearchedMs = now;
        _petsWait = true;
        for (uint32 entry : {NPC_FEUGEN_40, NPC_STALAGG_40})
        {
            Creature* pet = bot->FindNearestCreature(entry, 250.0f);
            if (!pet || pet->IsInCombat())
                _petsWait = false;
        }

        return _petsWait;
    }

    // mod-individual-progression's 40-player creatures, and where its script summons them
    static constexpr uint32 NPC_STALAGG_40 = 351001, NPC_FEUGEN_40 = 351002;
    static inline Position const STALAGG_HOME = {3450.45f, -2931.42f, 312.09f};
    static inline Position const FEUGEN_HOME = {3508.14f, -2988.65f, 312.09f};
    // 31 yd from the pet, outside its aggro range. The room mirrors in the line through Thaddius.
    static inline Position const STALAGG_WAIT = {3427.56f, -2952.56f, 311.3f};
    static inline Position const FEUGEN_WAIT = {3487.0f, -3012.0f, 311.3f};
    static inline Position const ROOM = {3479.3f, -2960.0f, 312.09f};
    static constexpr float PLATFORM_RADIUS = 30.0f;

    void Reset()
    {
        _unit = nullptr;
        _unitGuid.Clear();
        feugen = nullptr;
        stalagg = nullptr;
    }

    Unit* _unit = nullptr;
    ObjectGuid _unitGuid;
    Unit* feugen = nullptr;
    Unit* stalagg = nullptr;
    uint32 _petsSearchedMs = 0;
    bool _petsWait = false;
};

#endif
