/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TANKMEMBER_H
#define PLAYERBOTS_TANKMEMBER_H

#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "WaitForTankRules.h"

// Who counts as a tank in the wait and in the pack check's taunt question. PlayerbotAI::IsTank is unchanged: it
// misses a levelling player who tanks in a stance without the talents.
namespace WaitForTank
{
// A real player in Defensive Stance, Bear or Dire Bear Form, Frost Presence, or with Righteous Fury. A bot is
// a tank by PlayerbotAI::IsTank alone, so a stance a bot passes through does not make it one.
inline bool IsTankByAura(Player* player)
{
    return !GET_PLAYERBOT_AI(player) && HasTankAura([player](uint32_t spellId) { return player->HasAura(spellId); });
}

inline bool IsTank(Player* player) { return PlayerbotAI::IsTank(player) || IsTankByAura(player); }

// A tank, or the one the group marked as main tank (the explicit mark, or the first tank the group finds).
inline bool IsTankMember(Player* player, ObjectGuid mainTank)
{
    return IsTank(player) || player->GetGUID() == mainTank;
}
}  // namespace WaitForTank

#endif
