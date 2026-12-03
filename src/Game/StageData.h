#pragma once

#include "Boss.h"

struct Platform {
    float left;
    float right;
    float top;
};

using Platforms = std::array<Platform, 5>;

enum class StageId { Ruins, Forest, Citadel };

struct EnemySpawn {
    EnemyKind kind;
    float x;
};

struct StageDefinition {
    StageId id;
    const wchar_t* name;
    const wchar_t* bossName;
    Platforms surfaces;
    std::array<EnemySpawn, 2> enemies;
    BossKind boss;
    float startX, fieldGate, arenaGate, bossX;
    std::array<int, 2> enemyExperience;
    int bossExperience;
};

inline constexpr std::array<StageDefinition, 3> stageDefinitions{{
    {StageId::Ruins, L"황폐한 유적", L"유적의 수호자",
        {{{-16, 38, 0}, {-4.5f, -1, 1.55f}, {1, 5, 2.85f}, {7, 11, 1.35f}, {14, 19, 2.35f}}},
        {{{EnemyKind::Melee, 6.8f}, {EnemyKind::Ranged, 17.2f}}}, BossKind::Warden,
        -8, 22, 23.5f, 31.5f, {40, 45}, 285},
    {StageId::Forest, L"어둠의 숲", L"가시 여왕",
        {{{-18, 42, 0}, {-7, -3, 0.95f}, {-2.5f, 0.9f, 2.05f}, {5.6f, 9.6f, 1.70f}, {15, 21.4f, 2.10f}}},
        {{{EnemyKind::Stalker, 7.3f}, {EnemyKind::Hexer, 18.5f}}}, BossKind::Matriarch,
        -9, 24, 26, 34, {295, 320}, 635},
    {StageId::Citadel, L"잊혀진 성채", L"철의 섭정",
        {{{-14, 44, 0}, {-5.7f, -2.7f, 1.75f}, {2, 6.6f, 1.15f}, {8.7f, 11.9f, 2.33f}, {17.7f, 22.1f, 1.48f}}},
        {{{EnemyKind::Sentinel, 8.0f}, {EnemyKind::Arbalist, 19.4f}}}, BossKind::Regent,
        -7, 25.5f, 27.5f, 36.2f, {825, 995}, 3305},
}};

constexpr const StageDefinition& Definition(StageId id)
{
    return stageDefinitions[static_cast<std::size_t>(id)];
}
