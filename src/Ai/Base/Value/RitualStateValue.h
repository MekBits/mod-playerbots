/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RITUALSTATEVALUE_H
#define PLAYERBOTS_RITUALSTATEVALUE_H

#include "ObjectGuid.h"
#include "Value.h"

class PlayerbotAI;

// The summoning ritual a bot leads or takes part in.
struct RitualState
{
    ObjectGuid target;        // player the bot summons; empty when it helps at someone else's portal
    ObjectGuid stone;         // meeting stone the bot still has to reach and use
    uint32 channelSpell = 0;  // channel that keeps the bot in the ritual
    time_t since = 0;         // when the channel was started
    time_t until = 0;         // when walking to the meeting stone is given up

    void Clear() { *this = RitualState(); }
};

class RitualStateValue : public ManualSetValue<RitualState&>
{
public:
    RitualStateValue(PlayerbotAI* botAI) : ManualSetValue<RitualState&>(botAI, data, "ritual state") {}

private:
    RitualState data = RitualState();
};

#endif
