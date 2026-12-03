#pragma once

#include "StageArt.h"

#include <cmath>

enum class ForestPart { Far, Mid, Near, Ground, PlatformLong, PlatformMedium, PlatformShort, Rock,
    Plants, Vines, Foreground, Light, Shadow, Mote, Count };
enum class ForestQuality { Reduced, Full };
inline constexpr std::size_t ForestPartCount = static_cast<std::size_t>(ForestPart::Count);
inline constexpr std::size_t ForestBatchCapacity = ECLIPSE_FOREST_CAPACITY;

struct ForestImage { int x, y, width, height; };
using ForestImages = std::array<ForestImage, ForestPartCount>;

struct ForestQuad {
    ForestPart part;
    float left, top, width, height;
    float opacity = 1, u0 = 0, u1 = 1;
};

struct ForestBatch {
    std::array<ForestQuad, ForestBatchCapacity> quads{};
    std::size_t count = 0, overflow = 0;
};

struct ForestScene {
    ForestBatch world, foreground;
};

ForestScene ComposeForest(const Stage& stage, const StageArt& art, const ForestImages& images,
    ForestQuality quality = ForestQuality::Full);

ForestScene ComposeLandscape(const Stage& stage, const StageArt& art, const ForestImages& images,
    ForestQuality quality = ForestQuality::Full, bool spriteShadow = true);
