/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RunOutShared.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include <algorithm>
#include <iterator>

namespace RunOut
{
namespace
{
Attack const* FindAttack(uint32 entry)
{
    auto const it = std::find_if(std::begin(ATTACKS), std::end(ATTACKS),
                                 [entry](Attack const& attack) { return attack.creature == entry; });
    return it != std::end(ATTACKS) ? &*it : nullptr;
}
}  // namespace

bool IsRunOutCreature(uint32 entry)
{
    return FindAttack(entry) != nullptr;
}

Danger GetDanger(Player* bot, ObjectGuid caster)
{
    if (caster.IsEmpty())
        return {};

    Creature* creature = ObjectAccessor::GetCreature(*bot, caster);
    if (!creature || !creature->IsAlive())
        return {};

    Attack const* attack = FindAttack(creature->GetEntry());
    if (!attack || !creature->FindCurrentSpellBySpellId(attack->spell))
        return {};

    return {creature, attack};
}

bool IsSpotInReach(Danger const& danger, Player* bot, Position const& spot, float margin)
{
    if (danger.caster->GetExactDist(spot) > danger.attack->radius + margin)
        return false;

    // IsWithinLOS adds the caster's own collision height to z, so take it off to aim at the bot's head.
    float const z = spot.GetPositionZ() + bot->GetCollisionHeight() - danger.caster->GetCollisionHeight();
    return danger.caster->IsWithinLOS(spot.GetPositionX(), spot.GetPositionY(), z, VMAP::ModelIgnoreFlags::M2);
}

bool ShouldLeave(Player* bot, Danger const& danger)
{
    if (!danger.attack->tankHolds)
        return true;

    if (PlayerbotAI::IsMainTank(bot))
        return false;

    return !PlayerbotAI::IsTank(bot) || danger.caster->GetVictim() != bot;
}
}
