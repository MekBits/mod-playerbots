/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BRSMultipliers.h"
#include "BRSHelpers.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"

namespace
{
    constexpr float AREA_TAUNT_RADIUS = 10.0f;

    // Drakkisath on a tank who keeps him: another tank than the bot, and not burning.
    bool IsHeldByAnotherTank(Unit const* unit, Player const* bot)
    {
        if (!unit || unit->GetEntry() != BlackrockSpireHelpers::NPC_GENERAL_DRAKKISATH)
            return false;

        Unit* victim = unit->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        return tank && tank != bot && PlayerbotAI::IsTank(tank) &&
               !tank->HasAura(BlackrockSpireHelpers::SPELL_CONFLAGRATION);
    }
}

float BlackrockSpireDrakkisathTauntMultiplier::GetValue(Action* action)
{
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (!cast)
        return 1.0f;

    // By spell, not by action class: the engine's fallbacks cast the same spells under other actions.
    std::string const spell = cast->getSpell();
    if (spell == "challenging shout" || spell == "challenging roar")
    {
        Creature* boss = bot->FindNearestCreature(BlackrockSpireHelpers::NPC_GENERAL_DRAKKISATH, AREA_TAUNT_RADIUS);
        return IsHeldByAnotherTank(boss, bot) ? 0.0f : 1.0f;
    }

    if (spell == "righteous defense")
    {
        // Cast on a friend, it taunts whatever attacks that friend.
        Unit* ally = action->GetTarget();
        if (!ally)
            return 1.0f;

        for (Unit const* attacker : ally->getAttackers())
        {
            if (IsHeldByAnotherTank(attacker, bot))
                return 0.0f;
        }
        return 1.0f;
    }

    if (spell != "taunt" && spell != "hand of reckoning" && spell != "growl" && spell != "dark command" &&
        spell != "death grip" && spell != "mocking blow")
        return 1.0f;

    // Not "find target": it misses the boss until the bot has threat on him, and the pull's first taunt comes before that.
    return IsHeldByAnotherTank(action->GetTarget(), bot) ? 0.0f : 1.0f;
}
