/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ORDEREDTARGET_H
#define PLAYERBOTS_ORDEREDTARGET_H

class PlayerbotAI;
class Unit;

// The target has the group's skull or came from a player's order. Bots pick the skull before any other target, so it
// is an order as much as "attack" is.
bool IsOrderedTarget(PlayerbotAI* botAI, Unit* target);

#endif
