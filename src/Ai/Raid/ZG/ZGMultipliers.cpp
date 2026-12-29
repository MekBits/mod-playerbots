/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ZGMultipliers.h"
#include "AttackAction.h"
#include "GenericSpellActions.h"
#include "PetsAction.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"
#include "SpellAuraDefines.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TotemsShamanStrategy.h"
#include "UseItemAction.h"
#include "WarriorActions.h"
#include "ZGHelpers.h"
#include <algorithm>
#include <string>
#include <unordered_set>

using namespace ZulGurubHelpers;

namespace
{
// Totems, traps and auras keep dealing damage to whoever is in reach.
bool StaysBehindAndAttacks(std::string const& spell)
{
    static std::unordered_set<std::string> const spells = {
        "searing totem", "magma totem", "fire nova totem", "explosive trap", "immolation trap", "immolation aura"};
    return spells.count(spell);
}

// Call of the Elements drops whatever the fire slot of the totem bar holds.
bool CallsAttackingTotem(Player* bot)
{
    ActionButton const* fire = bot->GetActionButton(TOTEM_BAR_SLOT_FIRE);
    if (!fire || fire->GetType() != ACTION_BUTTON_SPELL)
        return false;

    uint32 const totem = fire->GetAction();
    return std::ranges::find(SEARING_TOTEM, totem) != std::end(SEARING_TOTEM) ||
           std::ranges::find(MAGMA_TOTEM, totem) != std::end(MAGMA_TOTEM);
}

// A cast that stops another one: a held member's heal still has to be stopped.
bool StopsACast(Action* action, SpellInfo const* info)
{
    // Some of them only stun, so the spell data does not tell.
    if (dynamic_cast<CastSpellOnEnemyHealerAction*>(action))
        return true;

    return info->HasEffect(SPELL_EFFECT_INTERRUPT_CAST) || info->HasAura(SPELL_AURA_MOD_SILENCE);
}

// Damage that can reach a unit other than the one it is cast at.
bool HitsBesideTarget(std::string const& spell, SpellInfo const* info)
{
    // Spell data says nothing of these.
    static std::unordered_set<std::string> const byName = {
        "sweeping strikes", "blade flurry", "bladestorm", "starfall", "living bomb", "fire nova"};
    if (byName.count(spell))
        return true;

    if (info->IsPositive())
        return false;

    if (info->IsAffectingArea())
        return true;

    for (SpellEffectInfo const& effect : info->Effects)
    {
        if (effect.ChainTarget > 1)
            return true;
    }

    return false;
}

bool IsDamageOverTime(SpellInfo const* info)
{
    for (SpellEffectInfo const& effect : info->Effects)
    {
        if (effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE || effect.ApplyAuraName == SPELL_AURA_PERIODIC_LEECH ||
            effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE_PERCENT)
            return true;
    }

    return false;
}
}  // namespace

float HighPriestThekalHoldTrioMultiplier::GetValueInEncounter(Action* action)
{
    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    bool const petAttack = dynamic_cast<PetAttackAction*>(action);
    if (!spellAction && !petAttack && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    ThekalTrio const trio = GetThekalTrio(bot);
    if (trio.above.empty())
        return 1.0f;

    Unit* target = petAttack ? AI_VALUE(Unit*, "current target") : action->GetTarget();
    bool const taunt = EncounterHelpers::IsTauntAction(bot, action);
    if (spellAction && !taunt)
    {
        std::string const spell = spellAction->getSpell();
        if (StaysBehindAndAttacks(spell) || (spell == "call of the elements" && CallsAttackingTotem(bot)))
            return 0.0f;

        SpellInfo const* info = trio.low.empty()
                                    ? nullptr
                                    : sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", spell));
        if (info && StopsACast(action, info))
            return 1.0f;

        if (info && (HitsBesideTarget(spell, info) || (trio.IsLow(target) && IsDamageOverTime(info))))
            return 0.0f;
    }

    if (!trio.IsHeld(target))
        return 1.0f;

    if (petAttack)
        return 0.0f;

    // Neither hurts the member, and its tank still needs both.
    if (PlayerbotAI::IsTank(bot) && (taunt || dynamic_cast<CastSunderArmorAction*>(action)))
        return 1.0f;

    if (!EncounterHelpers::IsDpsHoldCandidate(bot, action))
        return 1.0f;

    return EncounterHelpers::GetDpsHoldValue(bot, action);
}

float HakkarKeepPoisonousBloodMultiplier::GetValueInEncounter(Action* action)
{
    // Blood Siphon drains the players: on one with Poisonous Blood it damages Hakkar, on anyone else it heals him.
    // The poison is dispellable, so curing it hands Hakkar the heal.
    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction)
        return 1.0f;

    // The bots' poison cures. Abolish Poison and Cleansing Totem keep removing it after the cast.
    static std::unordered_set<std::string> const poisonRemovers = {
        "cure poison", "abolish poison", "cleanse", "purify", "cleanse spirit", "cure toxins", "stoneform",
        "cleansing totem", "call of the elements"};
    std::string const spell = spellAction->getSpell();
    if (!poisonRemovers.count(spell) || !AI_VALUE2(Unit*, "find target", "hakkar"))
        return 1.0f;

    if (spell == "abolish poison" || spell == "cleansing totem")
        return 0.0f;

    // Call of the Elements drops whatever the water slot of the totem bar holds.
    if (spell == "call of the elements")
    {
        ActionButton const* water = bot->GetActionButton(TOTEM_BAR_SLOT_WATER);
        bool const cleansingInSlot =
            water && water->GetType() == ACTION_BUTTON_SPELL && water->GetAction() == CLEANSING_TOTEM[0];
        return cleansingInSlot ? 0.0f : 1.0f;
    }

    Unit* target = action->GetTarget();
    return target && target->HasAura(static_cast<uint32>(ZulGurubSpells::SPELL_POISONOUS_BLOOD)) ? 0.0f : 1.0f;
}

float HighPriestVenoxisKeepRangedOutOfMeleeMultiplier::GetValueInEncounter(Action* action)
{
    // Meta melee, trap weave and firestarter walk ranged bots up to him, into the Holy Wrath chain.
    if (!dynamic_cast<ReachMeleeAction*>(action) && action->getName() != "demon charge")
        return 1.0f;

    if (PlayerbotAI::IsMainTank(bot) || (!PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot)))
        return 1.0f;

    return FindTrollFormVenoxis(bot) ? 0.0f : 1.0f;
}

float JindoTheHexxerKeepDelusionsMultiplier::GetValueInEncounter(Action* action)
{
    // Only a player with Delusions of Jin'do sees the shade haunting them, so the curse stays on.
    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction)
        return 1.0f;

    std::string const spell = spellAction->getSpell();
    if (spell != "remove curse" && spell != "remove lesser curse" && spell != "cleanse spirit")
        return 1.0f;

    Unit* target = action->GetTarget();
    return target && target->HasAura(static_cast<uint32>(ZulGurubSpells::SPELL_DELUSIONS_OF_JINDO)) ? 0.0f : 1.0f;
}

float BloodlordMandokirCauseNoThreatUnderGazeMultiplier::GetValueInEncounter(Action* action)
{
    // Heals, potions and trinkets cause threat too.
    bool const causesThreat = dynamic_cast<CastSpellAction*>(action) || dynamic_cast<AttackAction*>(action) ||
                              dynamic_cast<UseItemAction*>(action) || dynamic_cast<UseTrinketAction*>(action);
    return causesThreat && IsGazedByMandokir(bot) ? 0.0f : 1.0f;
}
