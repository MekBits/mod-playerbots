/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ACCOUNTBOTPREFSHOOKS_H
#define PLAYERBOTS_ACCOUNTBOTPREFSHOOKS_H

class Player;

class AccountBotPrefsHooks
{
public:
    virtual ~AccountBotPrefsHooks() = default;
    // Map threads call it: no database access. False without a master or with a bot as master.
    virtual bool PrefersSilentBots(Player* master) const = 0;
};

// Null unless a module sets it; every hook site is then a no-op.
inline AccountBotPrefsHooks* gAccountBotPrefsHooks = nullptr;

inline bool MasterPrefersSilentBots(Player* master)
{
    return gAccountBotPrefsHooks && gAccountBotPrefsHooks->PrefersSilentBots(master);
}

#endif
