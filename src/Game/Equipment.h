#pragma once

#include "Inventory.h"
#include <cstdint>

enum class EquipSlot { Weapon, Armor, Accessory, Count };

constexpr EquipSlot SlotFor(ItemKind kind) noexcept
{
    switch (kind) {
    case ItemKind::Weapon: return EquipSlot::Weapon;
    case ItemKind::Armor: return EquipSlot::Armor;
    case ItemKind::Accessory: return EquipSlot::Accessory;
    default: return EquipSlot::Count;
    }
}

class Equipment {
public:
    static constexpr std::size_t Capacity = static_cast<std::size_t>(EquipSlot::Count);
    const std::array<ItemId, Capacity>& Slots() const noexcept { return slots_; }
    bool Restore(const std::array<ItemId, Capacity>& slots) noexcept
    {
        for (std::size_t index = 0; index < slots.size(); ++index) {
            const auto id = slots[index];
            if (static_cast<std::size_t>(id) >= itemCatalog.size()) return false;
            if (id != ItemId::None && static_cast<std::size_t>(SlotFor(Describe(id).kind)) != index) return false;
        }
        slots_ = slots;
        return true;
    }

    Stats Bonuses() const noexcept
    {
        Stats total;
        for (const auto id : slots_) {
            const auto& bonus = Describe(id).bonus;
            total.attack += bonus.attack;
            total.defense += bonus.defense;
            total.health += bonus.health;
        }
        return total;
    }

    bool Equip(Inventory& inventory, std::size_t index) noexcept
    {
        if (index >= Inventory::Capacity) return false;
        auto& item = inventory.slots_[index];
        if (item.Empty()) return false;
        const auto slot = SlotFor(Describe(item.id).kind);
        if (slot == EquipSlot::Count) return false;
        auto& worn = slots_[static_cast<std::size_t>(slot)];
        const auto previous = worn;
        worn = item.id;
        item = previous == ItemId::None ? ItemStack{} : ItemStack{previous, 1};
        return true;
    }

    bool Unequip(Inventory& inventory, std::size_t index) noexcept
    {
        if (index >= Capacity || slots_[index] == ItemId::None || !inventory.Add({slots_[index], 1})) return false;
        slots_[index] = ItemId::None;
        return true;
    }

private:
    std::array<ItemId, Capacity> slots_{};
};

struct Loadout {
    Inventory inventory;
    Equipment equipment;
    std::uint64_t gold = 0;
};
