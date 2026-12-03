#pragma once

enum class Panel { None, Help, Inventory, Growth };

inline bool UpdatePanel(Panel& panel, bool viewChanged, bool worldView, bool canManage,
    bool helpPressed, bool inventoryPressed, bool growthPressed) noexcept
{
    const auto previous = panel;
    if (viewChanged) panel = Panel::None;
    Panel requested = Panel::None;
    if (worldView && helpPressed) requested = Panel::Help;
    if (canManage && growthPressed) requested = Panel::Growth;
    if (canManage && inventoryPressed) requested = Panel::Inventory;
    if (requested != Panel::None) panel = panel == requested ? Panel::None : requested;
    return panel != previous || requested != Panel::None;
}
