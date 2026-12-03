#pragma once

#include "Item.h"
#include <algorithm>

class Equipment;

class Inventory {
public:
    static constexpr std::size_t Capacity = 24;
    const std::array<ItemStack, Capacity>& Slots() const noexcept { return slots_; }
    bool Restore(const std::array<ItemStack, Capacity>& slots) noexcept
    {
        for (const auto& item : slots) {
            if (!ValidItemStack(item) || item.id == ItemId::Gold) return false;
        }
        slots_ = slots;
        return true;
    }
    unsigned Count(ItemId id) const noexcept
    {
        unsigned total = 0;
        for (const auto& slot : slots_) if (slot.id == id) total += slot.quantity;
        return total;
    }

    bool Add(ItemStack item) noexcept
    {
        if (item.Empty() || item.quantity == 0 || Describe(item.id).kind == ItemKind::Currency) return false;
        auto next = slots_;
        const unsigned limit = Describe(item.id).stackLimit;
        for (auto& slot : next) {
            if (slot.id != item.id) continue;
            const unsigned put = (std::min)(limit - slot.quantity, item.quantity);
            slot.quantity += put;
            item.quantity -= put;
            if (!item.quantity) { slots_ = next; return true; }
        }
        for (auto& slot : next) {
            if (!slot.Empty()) continue;
            const unsigned put = (std::min)(limit, item.quantity);
            slot = {item.id, put};
            item.quantity -= put;
            if (!item.quantity) { slots_ = next; return true; }
        }
        return false;
    }

    ItemStack Remove(std::size_t index, unsigned quantity) noexcept
    {
        if (index >= Capacity || quantity == 0 || slots_[index].Empty()) return {};
        auto& slot = slots_[index];
        const unsigned count = (std::min)(slot.quantity, quantity);
        const ItemStack removed{slot.id, count};
        slot.quantity -= count;
        if (!slot.quantity) slot = {};
        return removed;
    }

private:
    friend class Equipment;
    std::array<ItemStack, Capacity> slots_{};
};
