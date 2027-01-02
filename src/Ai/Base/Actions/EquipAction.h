/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_EQUIPACTION_H
#define PLAYERBOTS_EQUIPACTION_H

#include "ChatHelper.h"
#include "InventoryAction.h"
#include "Item.h"

class FindItemVisitor;
class Item;
class PlayerbotAI;

class EquipAction : public InventoryAction
{
public:
    EquipAction(PlayerbotAI* botAI, std::string const name = "equip") : InventoryAction(botAI, name) {}

    bool Execute(Event event) override;
    void EquipItems(ItemIds ids);
    ItemIds SelectInventoryItemsToEquip();
    // False when dead, in combat, casting or stunned.
    static bool CanChangeGear(Player* bot);

protected:
    // Returns false when the core refused the equip.
    bool EquipItem(Item* item);
    std::vector<Item*> SelectInventoryUpgrades();

private:
    void EquipItem(FindItemVisitor* visitor);
    // Asks the core to equip the item. Returns the text for the master, or nothing when the bot made no attempt.
    std::string RequestEquip(Item* item);
    bool IsWorn(ObjectGuid itemGuid, ItemTemplate const* itemProto) const;
};

class EquipUpgradesPacketAction : public EquipAction
{
public:
    explicit EquipUpgradesPacketAction(PlayerbotAI* botAI, std::string const name = "equip upgrades packet action") : EquipAction(botAI, name) {}

    bool Execute(Event event) override;

private:
    // Items the core refused. The bot does not try them again.
    GuidSet _refusedItems;
};

class EquipUpgradeAction : public EquipAction
{
public:
    explicit EquipUpgradeAction(PlayerbotAI* botAI, std::string const name = "equip upgrade") : EquipAction(botAI, name) {}

    bool Execute(Event event) override;
};

#endif
