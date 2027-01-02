/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZGHelpers.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "InstanceScript.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RtiTargetValue.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThreatHelpers.h"
#include <algorithm>

namespace ZulGurubHelpers
{
bool ThekalTrio::IsHeld(Unit const* unit) const
{
    return unit && std::find(held.begin(), held.end(), unit) != held.end();
}

bool ThekalTrio::IsLow(Unit const* unit) const
{
    return unit && std::find(low.begin(), low.end(), unit) != low.end();
}

ThekalTrio GetThekalTrio(Player* bot)
{
    ThekalTrio trio;
    uint32 const thekalData = static_cast<uint32>(ZulGurubBosses::DATA_THEKAL);
    if (!EncounterHelpers::IsBossInProgress(bot, MAP_ZUL_GURUB, thekalData))
        return trio;

    InstanceScript* instance = bot->GetInstanceScript();
    Creature* thekal = instance->GetCreature(thekalData);
    if (!thekal || thekal->HasAura(static_cast<uint32>(ZulGurubSpells::SPELL_TIGER_FORM)))
        return trio;

    std::vector<Unit*> standing;
    for (uint32 const data : {thekalData, DATA_LORKHAN, DATA_ZATH})
    {
        // A member who is down either died or lies at 1 health.
        Creature* member = instance->GetCreature(data);
        if (member && member->IsAlive() && member->GetHealth() > 1)
            standing.push_back(member);
    }

    for (Unit* member : standing)
    {
        if (member->GetHealthPct() > THEKAL_TRIO_FLOOR_PCT)
            trio.above.push_back(member);
    }

    if (trio.above.empty())
        return trio;

    for (Unit* member : standing)
    {
        if (member->GetHealthPct() <= THEKAL_TRIO_FLOOR_PCT)
            trio.held.push_back(member);
        if (member->GetHealthPct() <= THEKAL_TRIO_STOP_PCT)
            trio.low.push_back(member);
    }

    return trio;
}

bool IsGazedByMandokir(Player* bot)
{
    uint32 const gaze = static_cast<uint32>(ZulGurubSpells::SPELL_THREATENING_GAZE);
    if (bot->HasAura(gaze))
        return true;

    Unit* mandokir = FindThreatTarget(bot, "bloodlord mandokir");
    Spell const* spell = mandokir ? mandokir->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    return spell && spell->GetSpellInfo()->Id == gaze && spell->m_targets.GetUnitTargetGUID() == bot->GetGUID();
}

Unit* FindJindoSkullTarget(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Unit* marked = ObjectAccessor::GetUnit(*bot, group->GetTargetIcon(RtiTargetValue::skullIndex));
    uint32 const markedEntry = marked && marked->IsAlive() ? marked->GetEntry() : 0;
    uint32 const brainWashTotem = static_cast<uint32>(ZulGurubNpcs::NPC_BRAIN_WASH_TOTEM);
    // Several totems can stand at once and the nearest differs from bot to bot.
    if (markedEntry == brainWashTotem)
        return nullptr;

    if (Creature* totem = bot->FindNearestCreature(brainWashTotem, JINDO_TOTEM_SEARCH_RADIUS))
        return totem;

    uint32 const healingWard = static_cast<uint32>(ZulGurubNpcs::NPC_POWERFUL_HEALING_WARD);
    if (markedEntry == healingWard)
        return nullptr;

    return bot->FindNearestCreature(healingWard, JINDO_TOTEM_SEARCH_RADIUS);
}

Unit* FindTrollFormVenoxis(Player* bot)
{
    Unit* venoxis = FindThreatTarget(bot, "high priest venoxis");
    return venoxis && venoxis->GetHealthPct() > 50.0f ? venoxis : nullptr;
}

Position const* FindVenoxisWrathSpot(Player* bot)
{
    static Position const tankSpot(-12013.8f, -1723.9f, 39.3f);
    static Position const rangedSpot(-12025.8f, -1699.9f, 39.3f);
    constexpr float spotRadius = 3.0f;
    // The ranged go only once he is this far from their spot, so a tank who keeps him near it is not joined there.
    constexpr float rangedClearance = 19.0f;

    bool const mainTank = PlayerbotAI::IsMainTank(bot);
    if (!mainTank && !PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot))
        return nullptr;

    Unit* venoxis = FindTrollFormVenoxis(bot);
    if (!venoxis)
        return nullptr;

    Position const& spot = mainTank ? tankSpot : rangedSpot;
    bool const ready = mainTank ? venoxis->GetVictim() == bot : venoxis->GetExactDist(&rangedSpot) >= rangedClearance;
    return ready && bot->GetExactDist(&spot) > spotRadius ? &spot : nullptr;
}
}  // namespace ZulGurubHelpers
