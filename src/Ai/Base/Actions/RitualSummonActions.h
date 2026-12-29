/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RITUALSUMMONACTIONS_H
#define PLAYERBOTS_RITUALSUMMONACTIONS_H

#include "MovementActions.h"

class GameObject;
class Player;
class PlayerbotAI;

// "ritual [name]": summons the sender (or a named group member) with a nearby meeting stone, or with
// Ritual of Summoning when the bot is a warlock. The portal needs more participants; the other bots
// of the group join it through "use ritual portal".
class RitualSummonAction : public Action
{
public:
    RitualSummonAction(PlayerbotAI* botAI) : Action(botAI, "ritual") {}

    bool Execute(Event event) override;
};

class UseRitualStoneAction : public MovementAction
{
public:
    UseRitualStoneAction(PlayerbotAI* botAI) : MovementAction(botAI, "use ritual stone") {}

    bool Execute(Event event) override;
};

class UseRitualPortalAction : public MovementAction
{
public:
    UseRitualPortalAction(PlayerbotAI* botAI) : MovementAction(botAI, "use ritual portal") {}

    bool Execute(Event event) override;
};

// Keeps every other non-combat action from moving the bot or breaking its ritual channel.
class HoldRitualChannelAction : public Action
{
public:
    HoldRitualChannelAction(PlayerbotAI* botAI) : Action(botAI, "hold ritual channel") {}

    bool Execute(Event event) override;
};

// Drops the bot's part in a ritual and its claim on the player to summon.
void AbandonRitual(PlayerbotAI* botAI);

// A summoning portal of the bot's group that still lacks participants, or nullptr.
GameObject* FindRitualPortalToJoin(Player* bot);

#endif
