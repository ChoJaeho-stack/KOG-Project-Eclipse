#pragma once

#include <array>
#include <cstddef>

enum class ItemKind { Currency, Potion, Weapon, Armor, Accessory };
enum class Rarity { Common, Rare, Heroic };
enum class ItemId {
    None, Gold, Potion, GreaterPotion, IronSword, RunedBlade, EclipseBlade,
    LeatherArmor, GuardMail, RegentPlate, CopperRing, ThornCharm, CrownSeal
};

struct Stats {
    int attack = 0, defense = 0, health = 0;
};

struct Item {
    ItemKind kind;
    Rarity rarity;
    const wchar_t* name;
    const wchar_t* description;
    const wchar_t* icon;
    Stats bonus{};
    int heal = 0;
    unsigned stackLimit = 1;
};

inline constexpr std::array<Item, 13> itemCatalog{{
    {ItemKind::Currency, Rarity::Common, L"빈 슬롯", L"", L"-"},
    {ItemKind::Currency, Rarity::Common, L"골드", L"가방 칸을 차지하지 않는 화폐입니다.", L"G"},
    {ItemKind::Potion, Rarity::Common, L"회복 물약", L"체력을 최대 30 회복합니다.", L"+" , {}, 30, 9},
    {ItemKind::Potion, Rarity::Rare, L"상급 회복 물약", L"체력을 최대 55 회복합니다.", L"++", {}, 55, 9},
    {ItemKind::Weapon, Rarity::Common, L"철검", L"균형이 잡힌 철제 검입니다.", L"I", {4, 0, 0}},
    {ItemKind::Weapon, Rarity::Rare, L"룬 새김 검", L"새겨진 룬이 베기를 강화합니다.", L"R", {6, 0, 0}},
    {ItemKind::Weapon, Rarity::Heroic, L"일식의 검", L"유적의 수호자가 쓰던 검입니다.", L"E", {9, 0, 0}},
    {ItemKind::Armor, Rarity::Common, L"가죽 갑옷", L"가죽 안감을 덧댄 가벼운 갑옷입니다.", L"L", {0, 2, 4}},
    {ItemKind::Armor, Rarity::Rare, L"수비대 사슬 갑옷", L"성채 수비대가 입던 사슬 갑옷입니다.", L"M", {0, 4, 10}},
    {ItemKind::Armor, Rarity::Heroic, L"섭정의 판금 갑옷", L"마법을 깃들인 중갑입니다.", L"P", {0, 6, 12}},
    {ItemKind::Accessory, Rarity::Common, L"구리 반지", L"소박하지만 생명력을 높여 줍니다.", L"O", {0, 0, 10}},
    {ItemKind::Accessory, Rarity::Rare, L"가시 부적", L"은실로 가시를 엮은 부적입니다.", L"T", {2, 1, 14}},
    {ItemKind::Accessory, Rarity::Heroic, L"왕관의 인장", L"철의 섭정이 남긴 인장입니다.", L"C", {3, 2, 22}},
}};

constexpr const Item& Describe(ItemId id) noexcept { return itemCatalog[static_cast<std::size_t>(id)]; }

struct ItemStack {
    ItemId id = ItemId::None;
    unsigned quantity = 0;
    bool Empty() const noexcept { return id == ItemId::None; }
};

inline bool operator==(ItemStack a, ItemStack b) noexcept
{
    return a.id == b.id && a.quantity == b.quantity;
}

inline bool ValidItemStack(ItemStack item) noexcept
{
    if (static_cast<std::size_t>(item.id) >= itemCatalog.size()) return false;
    if (item.Empty()) return item.quantity == 0;
    return item.quantity > 0 && item.quantity <= Describe(item.id).stackLimit;
}
