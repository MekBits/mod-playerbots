/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "WaitForTankStrategy.h"

#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <tuple>
#include <vector>

#include "Action.h"
#include "AttackAction.h"
#include "DKActions.h"
#include "DruidActions.h"
#include "EncounterHelpers.h"
#include "GameTime.h"
#include "GenericSpellActions.h"
#include "Group.h"
#include "HunterActions.h"
#include "OrderedTarget.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "ShamanActions.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TankMember.h"
#include "ThreatManager.h"
#include "TrashFight.h"
#include "WarlockActions.h"

namespace
{
constexpr float TANK_NEAR_YD = 40.0f;
constexpr float HELD_YD = 10.0f;
constexpr float DANGER_HEALTH_PCT = 60.0f;

bool IsDamageSpell(SpellInfo const* info)
{
    for (SpellEffectInfo const& effect : info->Effects)
    {
        switch (effect.Effect)
        {
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
            case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
            case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
            case SPELL_EFFECT_HEALTH_LEECH:
                return true;
            default:
                break;
        }

        switch (effect.ApplyAuraName)
        {
            case SPELL_AURA_PERIODIC_DAMAGE:
            case SPELL_AURA_PERIODIC_DAMAGE_PERCENT:
            case SPELL_AURA_PERIODIC_LEECH:
                return true;
            default:
                break;
        }
    }

    return false;
}

bool IsControlAura(uint32 aura)
{
    switch (aura)
    {
        case SPELL_AURA_MOD_CONFUSE:
        case SPELL_AURA_MOD_FEAR:
        case SPELL_AURA_MOD_STUN:
        case SPELL_AURA_TRANSFORM:
            return true;
        default:
            return false;
    }
}

// An interrupt, a silence (Silencing Shot does damage too) or crowd control without damage: such a cast never waits.
bool IsInterruptOrControl(AiObjectContext* context, Action* action)
{
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (!cast)
        return false;

    uint32 const spellId = AI_VALUE2(uint32, "spell id", cast->getSpell());
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return false;

    bool control = false;
    for (SpellEffectInfo const& effect : info->Effects)
    {
        if (effect.Effect == SPELL_EFFECT_INTERRUPT_CAST || effect.ApplyAuraName == SPELL_AURA_MOD_SILENCE)
            return true;

        control = control || IsControlAura(effect.ApplyAuraName);
    }

    // A self transform such as a damage cooldown is no crowd control.
    return control && !info->IsPositive() && !IsDamageSpell(info);
}

// Support, healing totem and escape casts that harm nobody and that GetDpsHoldValue does not let through.
bool IsHarmlessCast(Player* bot, Action* action)
{
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (cast && WaitForTank::IsHarmlessSpell(cast->getSpell()))
        return true;

    return dynamic_cast<CastDivineHymnAction*>(action) || dynamic_cast<CastMendPetAction*>(action) ||
           dynamic_cast<CastInnervateAction*>(action) || dynamic_cast<CastInnervateOnHealerAction*>(action) ||
           dynamic_cast<CastHysteriaAction*>(action) || dynamic_cast<CastRuneTapAction*>(action) ||
           dynamic_cast<CastHealingStreamTotemAction*>(action) || dynamic_cast<CastLifeTapAction*>(action) ||
           EncounterHelpers::IsBlinkOrDisengage(bot, action);
}

// A creature that has a threat entry on a group member within the bot's sight: in combat with the group.
bool InCombatWithGroup(Group* group, Player* bot, Creature* mob)
{
    float const sight = sPlayerbotAIConfig.SightDistance;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInWorld() || member->GetMap() != bot->GetMap() ||
            (member != bot && bot->GetDistance2d(member) > sight))
            continue;

        if (member->GetThreatMgr().GetThreatenedByMeList().count(mob->GetGUID()))
            return true;
    }

    return false;
}

// The highest threat on the mob of anyone who is not a tank, pets among them.
float TopOtherThreat(Unit* mob, ObjectGuid mainTank)
{
    float top = 0.0f;
    for (ThreatReference const* ref : mob->GetThreatMgr().GetUnsortedThreatList())
    {
        Player* player = ref->GetVictim()->ToPlayer();
        if (ref->IsOffline() || (player && WaitForTank::IsTankMember(player, mainTank)))
            continue;

        top = std::max(top, ref->GetThreat());
    }

    return top;
}

// Off for a boss that the map's strategy handles, and while a dungeon clear leads.
bool WaitApplies(PlayerbotAI* botAI, TrashFight const& view)
{
    if (!view.inGroupInstance || view.clear || view.ownTactic)
        return false;

    // In an encounter whose boss nobody has seen yet, only a strategy that handles every boss takes the wait off.
    return !view.encounter || view.boss || !WaitForTank::HasOwnTactic(botAI->GetInstanceStrategy(), 0);
}

// What the bots of one group in one instance share: the fight's clock and the group's facts.
struct GroupWait
{
    // Normally only this instance's map thread. A "do" chat command is not queued for UpdateAI: it runs in the chat
    // hook, which for a bot's whisper is the sender's thread, possibly another map's.
    std::mutex lock;
    WaitForTank::Fight fight;
    WaitForTank::Facts facts;  // the group's part of the last read
    bool read = false;
    uint32 readAt = 0;
    bool ordered = false;  // a bot had an order on an idle mob ...
    uint32 orderedAt = 0;  // ... at this time
    ObjectGuid mainTank;
    std::vector<ObjectGuid> tanks;
    std::vector<ObjectGuid> mobs;
    std::map<ObjectGuid, WaitForTank::Trail> trails;

    void Read(PlayerbotAI* botAI, Group* group, bool ownTargetInCombat, uint32 now);

    // True when the tank is more than 3 yd from where he was a second ago.
    bool HasMoved(Player* tank, uint32 now)
    {
        return trails[tank->GetGUID()].Running(now, tank->GetPositionX(), tank->GetPositionY());
    }
};

// Map, instance, group.
WaitForTank::Registry<std::tuple<uint32, uint32, uint32>, GroupWait> groupWaits;

void GroupWait::Read(PlayerbotAI* botAI, Group* group, bool ownTargetInCombat, uint32 now)
{
    Player* bot = botAI->GetBot();
    TrashFight const view = ReadTrashFight(botAI, std::numeric_limits<float>::max());

    read = true;
    readAt = now;
    bool const mobOnTank = facts.mobOnTank;
    facts = WaitForTank::Facts();
    facts.applies = WaitApplies(botAI, view);
    facts.fight = WaitForTank::FightOn(fight, !view.mobs.empty(), view.fight, ownTargetInCombat);
    mainTank = PlayerbotAI::GetMainTankGuid(group);
    mobs = view.mobs;

    // A released fight only has to notice its end. What the last full read saw of the tanks stays.
    if (facts.fight && fight.released != WaitForTank::Release::None)
    {
        facts.mobOnTank = mobOnTank;
        fight.Step(facts, now);
        return;
    }

    tanks.clear();

    // A trail starts with the fight or an order, so a charge before the first mob is on a tank counts as running.
    bool const sample = facts.fight || (ordered && now - orderedAt < WaitForTank::LIMIT_MS);
    if (!sample)
        trails.clear();

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != bot->GetMap() ||
            !WaitForTank::IsTankMember(member, mainTank))
            continue;

        tanks.push_back(member->GetGUID());
        if (sample)
            HasMoved(member, now);
    }

    WaitForTank::Pack pack;
    std::map<ObjectGuid, WaitForTank::TankRun> tanksWithMob;

    for (ObjectGuid const& guid : mobs)
    {
        Unit* mob = botAI->GetUnit(guid);
        if (!mob || !mob->IsAlive())
            continue;

        Unit* victim = mob->GetVictim();
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        bool const victimTank = victimPlayer && WaitForTank::IsTankMember(victimPlayer, mainTank);

        bool const controlled = mob->IsPolymorphed() || mob->HasBreakableByDamageCrowdControlAura();
        bool const arrived = victimTank && (mob->GetExactDist(victim) <= HELD_YD || !mob->isMoving());
        float const tankThreat = victimTank ? mob->GetThreatMgr().GetThreat(victim) : 0.0f;
        float const otherThreat = victimTank ? TopOtherThreat(mob, mainTank) : 0.0f;
        bool const control = victimTank && WaitForTank::HasControl(arrived, tankThreat, otherThreat);
        if (victimTank)
            tanksWithMob[victim->GetGUID()].Add(victim->GetOrientation(), mob->GetPositionX() - victim->GetPositionX(),
                                                mob->GetPositionY() - victim->GetPositionY(), controlled, control);

        if (victimPlayer && group->IsMember(victimPlayer->GetGUID()) &&
            (victimPlayer->GetHealthPct() < DANGER_HEALTH_PCT ||
             (PlayerbotAI::IsHeal(victimPlayer) && mob->IsWithinMeleeRange(victimPlayer))))
            facts.danger = true;

        WaitForTank::Mob seen;
        seen.hasVictim = victim != nullptr;
        seen.controlled = controlled;
        seen.onTank = victimTank;
        seen.arrived = arrived;
        seen.tankThreat = tankThreat > 0.0f;
        pack.Add(seen);
    }

    facts.mobOnTank = !tanksWithMob.empty();
    facts.hold = pack.Hold();
    facts.onTanks = pack.OnTanks();

    for (auto it = trails.begin(); it != trails.end();)
        it = tanksWithMob.count(it->first) || std::find(tanks.begin(), tanks.end(), it->first) != tanks.end()
                 ? std::next(it)
                 : trails.erase(it);

    // A tank with a mob on him may stand outside the group. He is sampled also while he faces his mobs.
    for (auto const& [guid, run] : tanksWithMob)
        if (Player* tank = ObjectAccessor::GetPlayer(*bot, guid))
        {
            bool const moved = HasMoved(tank, now);
            facts.tankRunning = run.Runs(moved) || facts.tankRunning;
        }

    fight.Step(facts, now);
}
}  // namespace

void WaitForTankStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new WaitForTankMultiplier(botAI));
}

bool WaitForTankStrategy::ShouldWait(PlayerbotAI* botAI)
{
    if (!botAI->HasStrategy("wait for tank", BOT_STATE_COMBAT))
        return false;

    return botAI->GetAiObjectContext()->GetValue<bool>("wait for tank")->Get();
}

bool WaitForTankStrategy::HoldsApproach(PlayerbotAI* botAI)
{
    auto* value = dynamic_cast<WaitForTankValue*>(botAI->GetAiObjectContext()->GetUntypedValue("wait for tank"));
    return value && value->HoldsApproach();
}

float WaitForTankMultiplier::GetValue(Action* action)
{
    if (!WaitForTankStrategy::ShouldWait(botAI))
        return 1.0f;

    if (dynamic_cast<MeleeAction*>(action))
        return 0.0f;

    // A charge ends in a swing that the core starts itself, so it waits as long as the damage does.
    if (dynamic_cast<CastReachTargetSpellAction*>(action))
        return 0.0f;

    // Walking is held only before the fight and behind a running tank; otherwise it goes on.
    if (dynamic_cast<ReachMeleeAction*>(action))
        return WaitForTankStrategy::HoldsApproach(botAI) ? 0.0f : 1.0f;

    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (cast && WaitForTank::IsFighterSummon(cast->getSpell()))
        return 0.0f;

    // Damage cooldowns are self buffs to the dps hold, but would run out while the bot waits.
    if (EncounterHelpers::IsDpsCooldownAction(bot, action) && !IsInterruptOrControl(context, action))
        return 0.0f;

    if (IsHarmlessCast(bot, action))
        return 1.0f;

    // Other attack actions pick the target and bring healers into the combat engine.
    if (!EncounterHelpers::IsDpsHoldCandidate(bot, action) || dynamic_cast<AttackAction*>(action))
        return 1.0f;

    float const hold = EncounterHelpers::GetDpsHoldValue(bot, action);
    if (hold > 0.0f)
        return hold;

    return IsInterruptOrControl(context, action) ? 1.0f : 0.0f;
}

bool WaitForTankValue::Calculate()
{
    // The engine asks for every action it weighs: one answer per world tick and target is enough.
    uint32 const tick = static_cast<uint32>(GameTime::GetGameTimeMS().count());
    Unit* target = AI_VALUE(Unit*, "current target");
    ObjectGuid const guid = target ? target->GetGUID() : ObjectGuid::Empty;
    if (_evaluated && tick == _tick && guid == _target)
        return _waiting;

    _evaluated = true;
    _tick = tick;
    _target = guid;
    return Evaluate(target);
}

bool WaitForTankValue::Evaluate(Unit* target)
{
    uint32 const now = getMSTime();
    Group* group = bot->GetGroup();
    Map* map = bot->GetMap();
    if (!group || !map || !map->IsDungeon())
        return Step(WaitForTank::Fight(), WaitForTank::Facts(), now);

    Creature* mob = target ? target->ToCreature() : nullptr;
    bool const hostile = mob && mob->IsAlive() && bot->IsValidAttackTarget(mob);
    // A target left over from before is no order.
    bool const order = hostile && !mob->IsInCombat() && IsOrderedTarget(botAI, mob);

    std::shared_ptr<GroupWait> const shared =
        groupWaits.Get({map->GetId(), map->GetInstanceId(), group->GetGUID().GetCounter()}, now);
    std::lock_guard<std::mutex> guard(shared->lock);

    if (order)
    {
        shared->ordered = true;
        shared->orderedAt = now;
    }

    // The last read may be from just before the first mob: the bot's own target in combat asks for a new one.
    bool const missed =
        !shared->fight.On() && hostile && mob->IsInCombat() && InCombatWithGroup(group, bot, mob);
    if (!shared->read || missed || now - shared->readAt >= WaitForTank::SAMPLE_GAP_MS)
        shared->Read(botAI, group, missed, now);

    WaitForTank::Facts facts = shared->facts;
    facts.orderOnIdle = order;
    // A released bot, or one with nothing to wait for, looks at no tank and no mob of its own.
    if (!WaitForTank::NeedsOwnFacts(_clock, shared->fight, order, now))
        return Step(shared->fight, facts, now);

    // A tank is released until the fight ends, so one that stops being a tank mid-fight starts no new wait.
    bool const ownTacticBoss = IsDungeonOrWorldBoss(target) &&
                               WaitForTank::HasOwnTactic(botAI->GetInstanceStrategy(), target->GetEntry());
    facts.applies = facts.applies && !ownTacticBoss && !WaitForTank::IsTankMember(bot, shared->mainTank);

    for (ObjectGuid const& guid : shared->tanks)
    {
        Player* tank = ObjectAccessor::GetPlayer(*bot, guid);
        if (!tank || tank == bot || !tank->IsAlive() || bot->GetExactDist(tank) > TANK_NEAR_YD)
            continue;

        facts.tankNear = true;
        if (target && (tank->GetTarget() == target->GetGUID() || tank->GetVictim() == target))
            facts.tankSameTarget = true;
    }

    for (ObjectGuid const& guid : shared->mobs)
    {
        Unit* attacker = botAI->GetUnit(guid);
        if (attacker && attacker->IsAlive() && attacker->GetVictim() == bot)
            facts.ownVictim = true;
    }

    return Step(shared->fight, facts, now);
}

bool WaitForTankValue::Step(WaitForTank::Fight const& fight, WaitForTank::Facts const& facts, uint32 now)
{
    bool const waits = WaitForTank::Waits(_clock, fight, facts, now);

    if (waits && !_logged)
    {
        _logged = true;
        LOG_DEBUG("playerbots", "{} wait for tank: begin", bot->GetName());
    }
    // An order that shows no fight yet has not ended the wait.
    else if (!waits && _logged && (_clock.released != WaitForTank::Release::None || !_clock.started))
    {
        _logged = false;
        LOG_DEBUG("playerbots", "{} wait for tank: end ({})", bot->GetName(),
                  _clock.released == WaitForTank::Release::None ? "fight over"
                                                               : WaitForTank::ReleaseName(_clock.released));
    }

    _waiting = waits;
    _beforeFight = !fight.On();
    _tankRunning = facts.tankRunning;
    return waits;
}
