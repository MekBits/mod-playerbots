/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BOTROSTERHOOKS_H
#define PLAYERBOTS_BOTROSTERHOOKS_H

class Action;
class Event;
class Player;

class BotRosterHooks
{
public:
    virtual ~BotRosterHooks() = default;
    // Map threads: may only read an immutable snapshot.
    virtual bool KeepBuild(Player const* bot) const = 0;
    virtual bool AllowAction(Player* bot, Action* action, Event& event) const = 0;
    virtual bool CanControlBuild(Player const* bot, Player const* requester) const = 0;
    // World thread: RandomPlayerbotMgr::RemoveRandomBots must not log it out.
    virtual bool KeepOnline(Player const* bot) const = 0;
    // World thread, at startup and on .playerbots rndbot reload, before currentAssignments is read.
    virtual void OnAssignAccountTypes() = 0;
};

// Null unless a module sets it; every hook site is then a no-op.
inline BotRosterHooks* gBotRosterHooks = nullptr;

inline bool BotRosterKeepBuild(Player const* bot)
{
    return gBotRosterHooks && gBotRosterHooks->KeepBuild(bot);
}

#endif
