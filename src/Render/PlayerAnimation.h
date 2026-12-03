#pragma once

#include "../Game/Stage.h"

#include <algorithm>
#include <array>

struct PlayerPose {
    PlayerState state;
    Move move;
    unsigned ticks, landing;
    int attackAge;
    MoveData attack;
};

inline constexpr std::size_t PlayerFrameCount = 59;
#ifdef PHASE225_BASELINE
inline constexpr float HdCharacterDisplayScale = 1.12f;
#elif defined(PHASE226_BASELINE)
inline constexpr float HdCharacterDisplayScale = 1.12f * 1.15f;
#else
inline constexpr float HdCharacterDisplayScale = 1.12f * 1.15f * 1.10f;
#endif

inline std::size_t PlayerFrame(const PlayerPose& pose) noexcept
{
    const auto scaled = [](unsigned age, unsigned duration, unsigned count) {
        return (std::min)(age, duration - 1) * count / duration;
    };
    if (pose.state == PlayerState::Dead) return 55 + scaled(pose.ticks, 56, 4);
    if (pose.state == PlayerState::Hit) return 54 + scaled(pose.ticks, 24, 2);
    if (pose.state == PlayerState::Dodge) return 47 + scaled(pose.ticks, 32, 6);
    if (pose.state == PlayerState::Attack && pose.move != Move::None) {
        constexpr std::size_t first[]{0, 17, 23, 29, 35, 41};
        const auto age = static_cast<unsigned>(pose.attackAge);
        const auto start = static_cast<unsigned>(pose.attack.startup);
        const auto active = static_cast<unsigned>(pose.attack.active);
        const auto total = static_cast<unsigned>(pose.attack.total);
        const auto frame = age < start ? scaled(age, start, 2)
            : age < start + active ? 2 + scaled(age - start, active, 3)
            : 5;
        return first[static_cast<std::size_t>(pose.move)] + (total ? frame : 0);
    }
    if (pose.state == PlayerState::Jump) return pose.ticks < 10 ? 13 : 14;
    if (pose.state == PlayerState::Fall) return 15;
    if (pose.landing > 6) return 16;
    if (pose.state == PlayerState::Run) return 5 + (pose.ticks / 7) % 8;
    return 1 + (pose.ticks / 22) % 4;
}

inline std::size_t PlayerHdFrame(const PlayerPose& pose) noexcept
{
    if (pose.state == PlayerState::Hit) return pose.ticks < 12 ? 53 : 54;
    const auto frame = PlayerFrame(pose);
    if (frame < 1 || frame > 4) return frame;
    const auto cycle = pose.ticks % 216;
    if (cycle >= 171 && cycle < 179) return 4;
    constexpr std::size_t breathing[]{1, 2, 3, 2};
    return breathing[cycle / 18 % 4];
}

struct SpriteFrame {
    int x, y, width, height, anchorX, anchorY;
};

struct SpriteQuad {
    std::array<float, 4> rect; // left, top, width, height in clip space
    std::array<float, 4> uv;   // left, top, width, height in texture space
};

inline SpriteQuad ProjectPlayerSprite(const SpriteFrame& frame, int atlasWidth, int atlasHeight, int pixelsPerUnit,
    float x, float y, int facing, float scaleX, float scaleY, float displayScale = 1.0f) noexcept
{
    displayScale = std::clamp(displayScale, .5f, 1.5f);
    const bool flip = facing < 0;
    const float w = static_cast<float>(frame.width) / pixelsPerUnit * displayScale;
    const float h = static_cast<float>(frame.height) / pixelsPerUnit * displayScale;
    const float pivot = static_cast<float>(flip ? frame.width - frame.anchorX : frame.anchorX) / pixelsPerUnit * displayScale;
    return {{(x - pivot) * scaleX, (y + static_cast<float>(frame.anchorY) / pixelsPerUnit * displayScale) * scaleY, w * scaleX, h * scaleY},
        {static_cast<float>(frame.x + (flip ? frame.width : 0)) / atlasWidth, static_cast<float>(frame.y) / atlasHeight,
            static_cast<float>(flip ? -frame.width : frame.width) / atlasWidth, static_cast<float>(frame.height) / atlasHeight}};
}
