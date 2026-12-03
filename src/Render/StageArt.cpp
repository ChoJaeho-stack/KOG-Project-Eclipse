#include "StageArt.h"
#include "../Game/Stage.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr float pi = 3.14159265f;
constexpr ArtColor gold{0.92f, 0.67f, 0.33f, 1};
constexpr ArtColor silver{0.74f, 0.87f, 0.98f, 1};
constexpr ArtColor teal{0.29f, 0.76f, 0.80f, 1};
constexpr ArtColor red{0.92f, 0.27f, 0.37f, 1};
constexpr ArtColor violet{0.68f, 0.50f, 0.99f, 1};
constexpr ArtColor dark{0.079f, 0.096f, 0.155f, 1};
constexpr ArtColor white{1, 0.93f, 0.79f, 1};
constexpr ArtColor daylight{1, 0.90f, 0.59f, 1};
using Shape = ArtShape;

ArtColor Mix(ArtColor a, const ArtColor& b, float f)
{
    for (std::size_t i = 0; i < 3; ++i) a[i] += (b[i] - a[i]) * f;
    return a;
}

float Ease(float x)
{
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3 - 2 * x);
}

void Background(StageArt& art, const Stage& stage, bool arena, bool title, float time)
{
    const float x = stage.CameraX(), y = stage.CameraY();
    const auto location = stage.Layout().id;
    const float moonX = title ? x + 3.8f : x * 0.86f + 3.5f;
    const float sunY = y * 0.42f + 4.35f;
    art.Box(moonX, sunY, 17.4f, 3.6f, 3.6f, 0.1f, Mix(art.sky, daylight, 0.35f), 0, Shape::Round);
    art.Box(moonX, sunY, 17.2f, 2.85f, 2.85f, 0.1f, Mix(art.sky, daylight, 0.66f), 0, Shape::Round);
    art.Box(moonX, sunY, 17, 1.95f, 1.95f, 0.1f, daylight, 0, Shape::Round);
    if (location == StageId::Forest) {
        for (int i = 0; i < 4; ++i) {
            const float rayX = art.cameraX * 0.78f - 7 + i * 4.8f;
            art.Box(rayX, 3.35f + y * 0.32f, 8.4f, 0.69f, 11.0f, 0.1f, Mix(art.sky, daylight, 0.17f),
                -0.48f, Shape::Taper);
        }
    }
    const ArtColor haze = location == StageId::Forest ? teal : location == StageId::Citadel ? gold : violet;
    for (int i = 0; i < 17; ++i) {
        const float starX = x * 0.78f - 24 + i * 3.8f;
        const float starY = y * 0.35f + 2.65f + ((i * 11) % 13) * 0.37f;
        const float size = 0.075f + (i % 3) * 0.028f;
        art.Box(starX, starY, 18.6f, size, size, 0.1f, Mix(art.sky, haze, 0.42f), pi / 4);
    }
    if (title) {
        const float pulse = 0.72f + 0.10f * std::sin(time * 0.65f);
        art.Box(x, y + 2.15f, 11.9f, 6.2f, 3.65f, 0.05f,
            {0.82f, 0.61f, 0.31f, pulse * 0.28f}, time * 0.025f, Shape::MagicSigil);
    }
    for (int i = -6; i < 13; ++i) {
        const float seed = static_cast<float>((i + 6) * 7 % 11);
        const float farX = i * 5.2f + x * 0.76f;
        art.Box(farX, -0.35f + y * 0.27f, 13, 4.9f, 3.2f + seed * 0.32f, 0.35f,
            Mix(art.sky, location == StageId::Forest ? ArtColor{0.30f, 0.53f, 0.41f, 1}
                : ArtColor{0.49f, 0.57f, 0.72f, 1}, arena ? 0.77f : 0.64f), 0.72f, Shape::Bevel);
        const float midX = i * 4.7f + x * 0.45f;
        if (std::abs(midX - art.cameraX) > art.halfWidth + 5.0f) continue;
        const float height = 1.6f + seed * 0.29f;
        const bool detailed = std::abs(midX - art.cameraX) < 9.0f;
        if (location == StageId::Forest) {
            const ArtColor wood{0.30f, 0.42f, 0.29f, 1};
            const ArtColor leaves{0.33f, 0.59f, 0.34f, 1};
            const float base = -1.35f + y * 0.12f;
            art.Box(midX, base + height * 0.65f, 7, 0.45f, height * 1.30f, 0.47f, wood, 0.09f);
            art.Box(midX - 0.60f, base + height * 1.05f, 6.8f, 1.61f, 0.27f, 0.42f, wood, -0.65f);
            art.Box(midX + 0.62f, base + height * 1.34f, 6.6f, 3.3f, 1.36f, 0.50f, leaves, 0.26f, Shape::Round);
            if (detailed) {
                art.Box(midX - 0.46f, base + height * 1.52f, 6.55f, 2.8f, 1.26f, 0.5f,
                    Mix(leaves, daylight, 0.23f), -0.23f, Shape::Round);
                art.Box(midX + 0.63f, base + height * 0.95f, 6.33f, 0.08f, height * 0.75f, 0.17f,
                    Mix(wood, teal, 0.28f), -0.16f);
                art.Box(midX + 0.77f, base + height * 0.57f, 6.25f, 0.15f, 0.23f, 0.15f, Mix(leaves, teal, 0.55f), pi / 4);
            }
            continue;
        }
        if (location == StageId::Citadel) {
            const ArtColor masonry{0.53f, 0.43f, 0.40f, 1};
            const float top = 1.30f + height * 0.65f + y * 0.12f;
            art.Box(midX, top * 0.5f - 0.55f, 7, 2.1f, top + 1.1f, 0.55f, masonry);
            art.Box(midX, top, 6.8f, 2.81f, 0.27f, 0.45f, Mix(masonry, gold, 0.17f));
            if (detailed) {
                for (float side : {-0.98f, 0.0f, 0.98f}) {
                    art.Box(midX + side, top + 0.33f, 6.75f, 0.48f, 0.55f, 0.44f, masonry);
                }
                art.Box(midX, top - 0.8f, 6.57f, 0.64f, 1.38f, 0.24f, Mix(masonry, gold, 0.48f), 0, Shape::Bevel);
                art.Box(midX, top - 0.8f, 6.40f, 0.18f, 0.83f, 0.18f, daylight, 0, Shape::Round);
                art.Box(midX + 0.48f, top - 1.2f, 6.50f, 0.45f, 1.45f, 0.15f, Mix(masonry, red, 0.33f));
            }
            continue;
        }
        const ArtColor stone = arena ? ArtColor{0.56f, 0.52f, 0.57f, 1} : ArtColor{0.56f, 0.62f, 0.55f, 1};
        art.Box(midX, -1.2f + y * 0.12f + height * 0.5f, 7, 0.94f, height, 0.45f, stone);
        art.Box(midX, -1.04f + y * 0.12f + height, 6.9f, 1.35f, 0.23f, 0.44f, Mix(stone, violet, 0.18f));
        if ((i & 1) == 0) {
            art.Box(midX + 2.26f, -1.0f + y * 0.12f + height * 0.78f, 7.05f, 4.55f, 0.20f, 0.50f,
                stone, 0.13f);
            if (detailed) {
                art.Box(midX + 0.75f, -0.77f + y * 0.12f + height * 0.68f, 6.83f, 1.6f, 0.22f, 0.4f, stone, 0.72f);
                art.Box(midX - 0.09f, -0.95f + y * 0.12f + height * 0.56f, 6.56f, 0.09f, 0.65f, 0.16f,
                    Mix(stone, gold, 0.23f));
            }
        }
    }
}

void Terrain(StageArt& art, const Stage& stage, bool arena)
{
    const auto location = stage.Layout().id;
    const ArtColor rim = location == StageId::Forest ? ArtColor{0.42f, 0.59f, 0.37f, 1}
        : location == StageId::Citadel ? ArtColor{0.63f, 0.46f, 0.33f, 1}
        : arena ? ArtColor{0.69f, 0.37f, 0.67f, 1} : ArtColor{0.58f, 0.51f, 0.45f, 1};
    for (const auto& platform : stage.Layout().surfaces) {
        const float width = platform.right - platform.left;
        const float center = (platform.right + platform.left) * 0.5f;
        const float depth = platform.top == 0 ? 2.7f : 0.44f;
        if (!art.Visible(center, platform.top - depth * 0.5f, width * 0.5f, depth * 0.5f + 0.3f)) continue;
        art.Box(center, platform.top - depth * 0.5f, 0.35f, width, depth, 1.12f,
            arena ? ArtColor{0.23f, 0.16f, 0.27f, 1} : ArtColor{0.22f, 0.25f, 0.31f, 1});
        art.Box(center, platform.top - 0.06f, -0.02f, width, 0.12f, 1.25f, rim);
        art.Box(center, platform.top - 0.18f, -0.21f, width, 0.06f, 0.90f, Mix(rim, dark, 0.5f));
        constexpr float spacing = 1.45f;
        const float origin = platform.left + 0.55f;
        const float left = art.cameraX - art.halfWidth - 0.6f;
        const float right = (std::min)(platform.right - 0.3f, art.cameraX + art.halfWidth + 0.6f);
        const float first = origin + spacing * (std::max)(0.0f, std::ceil((left - origin) / spacing));
        for (float tile = first; tile < right; tile += spacing) {
            art.Box(tile, platform.top - 0.32f, -0.28f, 0.54f, 0.10f, 0.52f, Mix(rim, dark, 0.35f), -0.17f);
            if (std::abs(tile - art.cameraX) > 10.0f) continue;
            if (location != StageId::Citadel) {
                const auto leaf = Mix(rim, {0.32f, 0.66f, 0.24f, 1}, 0.65f);
                art.Box(tile + 0.32f, platform.top + 0.08f, -0.12f, 0.16f, 0.28f, 0.27f, leaf, -0.34f, Shape::Taper);
                art.Box(tile + 0.45f, platform.top + 0.045f, -0.16f, 0.14f, 0.21f, 0.28f,
                    Mix(leaf, teal, 0.25f), 0.42f, Shape::Diamond);
            } else {
                art.Box(tile + 0.30f, platform.top - 0.27f, -0.29f, location == StageId::Citadel ? 0.10f : 0.046f,
                    0.15f, 0.24f, Mix(rim, gold, 0.24f), location == StageId::Ruins ? 0.48f : 0);
            }
        }
    }
    for (int i = -4; i <= 8; ++i) {
        const float x = i * 4.25f + art.cameraX * -0.12f;
        art.Box(x, -1.82f, -1.8f, 0.32f, 1.3f, 0.3f, dark, 0.32f);
        art.Box(x + 0.34f, -2.0f, -1.81f, 0.19f, 0.95f, 0.3f, dark, -0.38f);
    }
}

void FloraGarden(StageArt& art, const Stage& stage, float time)
{
    const float x = art.cameraX;
    const float y = art.cameraY;
    const ArtColor blush{0.93f, 0.71f, 0.80f, 1};
    const ArtColor leaf{0.50f, 0.74f, 0.58f, 1};
    const ArtColor paleLeaf{0.70f, 0.84f, 0.68f, 1};
    const ArtColor stone{0.86f, 0.79f, 0.70f, 1};

    // Layered pastel hedges and distant flower beds. These stay behind Flora's
    // independent aura and sprite passes and scroll at a slower rate.
    for (int i = -5; i <= 7; ++i) {
        const float seed = static_cast<float>((i * 7 + 19) % 5);
        const float farX = i * 4.8f + x * 0.78f;
        art.Box(farX, -0.25f + y * 0.18f, 13.2f, 5.4f, 2.7f + seed * 0.22f,
            0.2f, Mix({0.77f, 0.88f, 0.91f, 1}, paleLeaf, 0.36f), 0, Shape::Round);
        const float midX = i * 3.7f + x * 0.43f;
        if (std::abs(midX - x) > art.halfWidth + 2.0f) continue;
        art.Box(midX, -1.02f + y * 0.10f + seed * 0.07f, 8.2f, 3.1f, 1.7f,
            0.26f, Mix(leaf, blush, 0.16f + 0.025f * seed), 0, Shape::Round);
        for (int flower = 0; flower < 3; ++flower) {
            const float fx = midX + (flower - 1) * 0.68f;
            const float fy = -0.39f + y * 0.10f + 0.12f * std::sin(time * 1.2f + i + flower);
            art.Box(fx, fy, 7.9f, 0.19f, 0.19f, 0.09f,
                flower == 1 ? ArtColor{0.99f, 0.82f, 0.44f, 1} : blush, pi / 4, Shape::Round);
            art.Box(fx, fy - 0.22f, 7.88f, 0.045f, 0.25f, 0.06f, leaf);
        }
    }
    // Warm stone walk slabs beneath/around the real collision platforms.
    for (const auto& platform : stage.Layout().surfaces) {
        const float width = platform.right - platform.left;
        const float center = (platform.right + platform.left) * 0.5f;
        if (!art.Visible(center, platform.top - 1.35f, width * 0.5f, 1.6f)) continue;
        const float slabDepth = platform.top == 0 ? 2.65f : 0.44f;
        art.Box(center, platform.top - slabDepth * 0.5f + 0.035f, 0.29f,
            width, slabDepth, 1.06f, stone);
        art.Box(center, platform.top - 0.055f, 0.14f, width, 0.11f, 1.1f,
            {0.98f, 0.90f, 0.79f, 1});
        const float first = (std::max)(platform.left + 0.65f, x - art.halfWidth - 0.5f);
        const float last = (std::min)(platform.right - 0.45f, x + art.halfWidth + 0.5f);
        for (float tile = first; tile < last; tile += 1.35f) {
            art.Box(tile, platform.top - 0.31f, 0.02f, 0.035f, 0.48f, 0.78f,
                {0.75f, 0.66f, 0.62f, 1});
            if (std::abs(tile - x) < 8.0f && (static_cast<int>(tile * 10) & 1) == 0) {
                const float sway = std::sin(time * 1.4f + tile) * 0.06f;
                art.Box(tile + 0.25f, platform.top + 0.20f, -0.08f, 0.10f, 0.30f, 0.18f,
                    leaf, -0.25f + sway, Shape::Taper);
                art.Box(tile + 0.34f, platform.top + 0.34f, -0.10f, 0.17f, 0.17f, 0.13f,
                    {0.98f, 0.63f, 0.80f, 1}, pi / 4, Shape::Round);
                art.Box(tile + 0.34f, platform.top + 0.34f, -0.12f, 0.06f, 0.06f, 0.08f,
                    {1.0f, 0.86f, 0.52f, 1}, 0, Shape::Round);
            }
        }
    }
}

void Gauge(StageArt& art, float x, float y, float z, float w, float h, float fraction, ArtColor tint)
{
    art.Box(x, y, z, w + 0.10f, h + 0.08f, 0.04f, gold);
    art.Box(x, y, z - 0.04f, w, h, 0.04f, dark);
    const float fill = (w - 0.08f) * std::clamp(fraction, 0.0f, 1.0f);
    art.Box(x - (w - 0.08f) * 0.5f + fill * 0.5f, y, z - 0.08f, fill, h * 0.72f, 0.04f, tint);
}

float Fraction(const Health& hp)
{
    return static_cast<float>(hp.Value()) / hp.Maximum();
}

void Warrior(StageArt& art, const Stage& stage, float time, float sincePose)
{
    const auto& p = stage.GetPlayer();
    const auto state = p.State();
    const auto& swing = p.Swing();
    const auto move = swing.Current();
    const float facing = static_cast<float>(p.Facing());
    const float blend = Ease(sincePose / 0.10f);
    const float gait = state == PlayerState::Run ? std::sin(time * 15) * blend : 0;
    const float landing = stage.LandingTicks() / 14.0f;
    const bool airborne = state == PlayerState::Jump || state == PlayerState::Fall;
    float crouch = landing * 0.23f + (airborne ? 0.13f * blend : 0);
    float tilt = -0.13f * gait;
    if (state == PlayerState::Dodge) { crouch += 0.37f * blend; tilt = -0.66f * blend; }
    if (state == PlayerState::Dead) { crouch = 0; tilt = -1.44f * Ease(sincePose / 0.37f); }
    if (state == PlayerState::Hit) tilt = 0.29f * std::sin(pi * Ease(sincePose / 0.19f));
    const float bob = std::sin(time * 3.5f) * 0.025f + std::abs(gait) * 0.055f;
    float blade = -0.62f + gait * 0.26f;
    if (move != Move::None) {
        const auto& data = swing.Data();
        const float wind = Ease(static_cast<float>(swing.Age()) / data.startup);
        const float cut = Ease(static_cast<float>(swing.Age() - data.startup) / (data.active + 2));
        const float recover = Ease(static_cast<float>(swing.Age() - data.startup - data.active) /
            (data.total - data.startup - data.active));
        const float sign = move == Move::Slash2 || move == Move::Burst ? -1.0f : 1.0f;
        blade = -0.62f + sign * (1.3f * wind - 2.8f * cut) * (1 - recover);
        tilt = -0.23f * cut * (1 - recover);
    }
    const float sinTilt = std::sin(tilt), cosTilt = std::cos(tilt);
    const float drop = state == PlayerState::Dead ? 0.48f * Ease(sincePose / 0.37f) : crouch;
    const ArtColor steel = state == PlayerState::Hit ? Mix(silver, white, 1 - blend)
        : state == PlayerState::Dodge ? Mix(silver, teal, 0.5f) : silver;
    const auto part = [&](float x, float y, float z, float w, float h, ArtColor color, float angle = 0,
        Shape shape = Shape::Bevel) {
        const float v = y - 0.66f;
        art.Box(p.X() + (x * cosTilt - v * sinTilt) * facing,
            p.Y() + 0.66f + (x * sinTilt + v * cosTilt) + bob - drop, z,
            w, h, 0.22f, color, (angle + tilt) * facing, shape);
    };
    const ArtColor cloak{0.32f, 0.15f, 0.41f, 1};
    const float cloth = std::sin(time * 5.4f) * 0.11f + gait * 0.2f;
    part(-0.36f, 0.75f, 0.13f, 0.48f, 0.96f, cloak, -0.30f + cloth, Shape::Taper);
    part(-0.45f, 0.43f, 0.06f, 0.23f, 0.53f, Mix(cloak, violet, 0.20f), -0.32f + gait * 0.28f);
    const float tuck = airborne ? 0.13f * blend : 0;
    part(-0.14f - gait * 0.14f, 0.24f + tuck, 0.0f, 0.18f, 0.46f, dark, gait * 0.5f + tuck * 2);
    part(0.15f + gait * 0.17f, 0.25f + tuck, -0.12f, 0.19f, 0.45f, steel, -gait * 0.48f - tuck * 2);
    part(0.17f + gait * 0.22f, 0.075f, -0.22f, 0.29f, 0.14f, dark);
    part(0, 0.75f, -0.03f, 0.52f, 0.58f, steel, -0.10f, Shape::Taper);
    part(0.02f, 0.85f, -0.18f, 0.33f, 0.24f, Mix(steel, dark, 0.38f), -0.16f);
    part(0.05f, 0.84f, -0.31f, 0.10f, 0.10f, teal, pi / 4);
    part(0.04f, 0.69f, -0.16f, 0.31f, 0.064f, Mix(steel, gold, 0.42f), -0.06f);
    part(0, 0.56f, -0.18f, 0.53f, 0.14f, dark);
    part(0.045f, 0.57f, -0.31f, 0.14f, 0.12f, gold);
    constexpr ArtColor skin{0.93f, 0.68f, 0.54f, 1}, hair{0.23f, 0.19f, 0.32f, 1};
    part(0.07f, 1.27f, -0.10f, 0.33f, 0.41f, skin, -0.09f, Shape::Round);
    part(0.18f, 1.25f, -0.24f, 0.14f, 0.085f, skin, -0.30f, Shape::Diamond);
    part(-0.01f, 1.43f, -0.26f, 0.35f, 0.16f, hair, -0.14f, Shape::Round);
    part(-0.14f, 1.34f, -0.24f, 0.19f, 0.30f, hair, -0.26f + cloth, Shape::Taper);
    part(0.10f, 1.38f, -0.37f, 0.26f, 0.074f, Mix(hair, violet, 0.34f), -0.45f, Shape::Taper);
    part(0.15f, 1.29f, -0.39f, 0.085f, 0.034f, dark, 0.02f);
    part(0.11f, 1.10f, -0.25f, 0.25f, 0.088f, Mix(steel, dark, 0.40f), -0.14f);
    part(-0.20f, 1.00f, -0.18f, 0.28f, 0.20f, gold, -0.16f);
    part(0.28f, 0.91f, -0.25f, 0.19f, 0.41f, steel, blade * 0.48f);
    const float handX = 0.40f + std::sin(blade * 0.50f) * 0.17f;
    const float handY = 0.88f + std::cos(blade) * 0.15f;
    part(handX, handY, -0.42f, 0.21f, 0.18f, gold, blade);
    const float sx = -std::sin(blade), sy = std::cos(blade);
    const auto weapon = stage.Items().equipment.Slots()[static_cast<std::size_t>(EquipSlot::Weapon)];
    const ArtColor edge = weapon == ItemId::EclipseBlade ? violet : weapon == ItemId::RunedBlade ? gold : teal;
    part(handX + sx * 0.48f, handY + sy * 0.48f, -0.44f, 0.16f, 0.89f, silver, blade);
    part(handX + sx * 0.94f, handY + sy * 0.94f, -0.45f, 0.16f, 0.29f, silver, blade, Shape::Taper);
    part(handX + sx * 0.50f, handY + sy * 0.50f, -0.57f, 0.044f, 0.80f, edge, blade);
    part(handX + sx * 0.15f, handY + sy * 0.15f, -0.60f, 0.35f, 0.075f, gold, blade);
}

void Monsters(StageArt& art, const Stage& stage, float time, unsigned sprites)
{
    const auto& enemies=stage.Monsters();
    for (unsigned index=0;index<enemies.size();++index) {
        if (!stage.MonsterActive(index)) continue;
        const auto& m=enemies[index];
        const float x = m.X();
        const float f = static_cast<float>(m.Facing());
        const bool mage = m.Ranged();
        const auto kind = m.Kind();
        const bool forest = kind == EnemyKind::Stalker || kind == EnemyKind::Hexer;
        const bool iron = kind == EnemyKind::Sentinel || kind == EnemyKind::Arbalist;
        const bool alive = m.Hp().Alive();
        if (!m.Shot().active && !art.Visible(x, 0.9f, 1.25f, 1.1f)) continue;
        const auto state = m.State();
        const float crouch = state == EnemyState::Windup ? 0.19f : 0;
        const float gait = state == EnemyState::Chase ? std::sin(time * (mage ? 8 : 13)) : 0;
        const float y = (mage && alive ? 0.11f + std::sin(time * 4) * 0.07f : 0) - crouch;
        const ArtColor tint = state == EnemyState::Hit ? white : state == EnemyState::Windup ? gold
            : forest ? (mage ? teal : ArtColor{0.29f, 0.48f, 0.25f, 1})
            : iron ? (mage ? ArtColor{0.63f, 0.47f, 0.26f, 1} : silver)
            : mage ? ArtColor{0.46f, 0.34f, 0.75f, 1} : ArtColor{0.57f, 0.30f, 0.28f, 1};
        if ((sprites & (1u << index)) != 0) {
            if(alive) Gauge(art,x,1.92f,-.65f,1.06f,.11f,Fraction(m.Hp()), mage ? violet : red);
        } else if (!alive) {
            art.Box(x, 0.10f, 0, 0.83f, 0.18f, 0.38f, dark, -0.12f);
        } else {
            const float bodyWidth = iron ? 0.81f : forest && !mage ? 0.83f : mage ? 0.49f : 0.67f;
            art.Box(x, y + (forest && !mage ? 0.45f : 0.57f), 0, bodyWidth, 0.82f, 0.46f, tint, f * gait * 0.08f);
            art.Box(x, y + 1.12f, -0.10f, mage ? 0.51f : 0.57f, 0.53f, 0.44f, dark,
                mage ? 0.30f : 0, mage ? Shape::Taper : Shape::Bevel);
            art.Box(x + 0.10f * f, y + 1.13f, -0.36f, 0.22f, 0.085f, 0.12f, mage ? violet : red);
            art.Box(x - f * 0.08f, y + 0.79f, -0.23f, 0.39f, 0.28f, 0.18f,
                Mix(tint, dark, 0.44f), mage ? f * 0.36f : -f * 0.13f);
            art.Box(x + f * 0.10f, y + 0.75f, -0.35f, 0.11f, 0.11f, 0.09f,
                forest ? teal : iron ? gold : red, pi / 4);
            if (state == EnemyState::Windup) {
                art.Box(x, y + 1.93f, -0.72f, 0.19f, 0.19f, 0.08f, gold, pi / 4);
                art.Box(x, y + 1.93f, -0.79f, 0.085f, 0.085f, 0.06f, white, pi / 4);
            }
            for (float side : {-1.0f, 1.0f}) {
                art.Box(x + side * 0.24f, y + 0.27f + side * gait * 0.05f, 0.0f, 0.24f, 0.50f,
                    0.29f, tint, side * (mage ? 0.25f : gait * 0.35f));
                if (!mage) art.Box(x + side * 0.24f, y + 1.37f, -0.08f, 0.14f, 0.29f, 0.20f, gold, side * -0.40f);
            }
            if (kind == EnemyKind::Arbalist) {
                art.Box(x + f * 0.40f, y + 0.83f, -0.3f, 0.74f, 0.15f, 0.20f, gold);
                art.Box(x + f * 0.54f, y + 0.82f, -0.32f, 0.15f, 0.56f, 0.20f, silver, f * -0.12f);
            } else if (mage) {
                art.Box(x + f * 0.52f, y + 0.73f, -0.22f, 0.075f, 1.35f, 0.13f, gold, -f * 0.13f);
                art.Box(x + f * 0.60f, y + 1.48f, -0.25f, 0.26f, 0.26f, 0.18f, violet, pi / 4);
            } else if (kind == EnemyKind::Sentinel) {
                art.Box(x - f * 0.34f, y + 0.69f, -0.36f, 0.41f, 0.66f, 0.18f, gold, 0.13f);
                art.Box(x + f * 0.43f, y + 1.03f, -0.30f, 0.17f, 0.82f, 0.18f, silver, f * -0.45f);
            } else {
                art.Box(x + f * 0.52f, y + 0.77f, -0.25f, 0.35f, 0.52f, 0.32f, state == EnemyState::Strike ? red : tint, -f * 0.53f);
            }
            switch (kind) {
            case EnemyKind::Melee:
                art.Box(x - f * .32f, y + .83f, -.25f, .30f, .40f, .18f, red, .25f, Shape::Taper);
                break;
            case EnemyKind::Ranged:
                art.Box(x - f * .23f, y + .52f, -.20f, .25f, .85f, .18f, violet, -.24f, Shape::Taper);
                break;
            case EnemyKind::Stalker:
                art.Box(x - f * .25f, y + .88f, -.24f, .37f, .45f, .18f, teal, -.63f, Shape::Diamond);
                break;
            case EnemyKind::Hexer:
                art.Box(x, y + 1.41f, -.25f, .48f, .27f, .18f, teal, 0, Shape::Round);
                break;
            case EnemyKind::Sentinel:
                art.Box(x - f * .34f, y + .76f, -.49f, .20f, .38f, .18f, silver, .08f, Shape::Diamond);
                break;
            case EnemyKind::Arbalist:
                art.Box(x - f * .28f, y + .91f, -.24f, .36f, .29f, .18f, gold, -.24f, Shape::Bevel);
                break;
            }
            Gauge(art, x, 1.70f, -0.65f, 1.06f, 0.11f, Fraction(m.Hp()), mage ? violet : red);
        }
        if (m.Shot().active) {
            const auto& shot = m.Shot();
            if (kind == EnemyKind::Ranged && (sprites & (1u << index)) != 0) {
                art.Box(shot.x, shot.y, -0.59f, shot.halfWidth * 1.8f, shot.halfHeight * 1.8f,
                    .19f, violet, 0, Shape::Round);
                art.Box(shot.x, shot.y, -.70f, shot.halfWidth, shot.halfHeight, .035f, white, 0, Shape::Round);
                art.Box(shot.x-shot.direction*.19f,shot.y,-.56f,.34f,.085f,.10f,violet,0,Shape::Taper);
            } else {
                art.Box(shot.x, shot.y, -0.59f, shot.halfWidth * 1.8f, shot.halfHeight * 1.8f, 0.19f,
                    iron ? gold : forest ? teal : violet, iron ? 0 : time * 9);
                art.Box(shot.x - shot.direction * 0.25f, shot.y, -0.58f, 0.42f, 0.084f, 0.18f, teal);
            }
        }
    }
}

void BossArt(StageArt& art, const Stage& stage, float time, float defeat, float arrival, float flash,bool sprite)
{
    const auto& boss = stage.GetBoss();
    const auto state = boss.State();
    constexpr ArtColor phases[][3]{{teal, violet, red}, {{0.35f, 0.81f, 0.43f, 1}, gold, violet},
        {silver, gold, red}};
    const auto kind = boss.Kind();
    const ArtColor glow = phases[static_cast<int>(kind)][boss.Phase() - 1];
    const float x = boss.X();
    const float intro = Ease(arrival / 0.55f);
    const float fall = Ease(defeat / 0.65f);
    const float wind = state == BossState::Tell ? 0.5f + 0.5f * std::sin(time * 22) : 0;
    const float attack = state == BossState::Active ? Ease(boss.TicksLeft() / 14.0f) : 0;
    const float scaleY = (0.53f + 0.47f * intro) * (1 - 0.83f * fall);
    const ArtColor armor = Mix(Mix({0.26f, 0.27f, 0.36f, 1}, glow, 0.36f),
        white, (std::max)(flash, state == BossState::Transition ? (0.55f + 0.28f * std::sin(time * 28)) : wind * 0.55f));
    if (arrival < 0.6f) {
        const float opening = Ease(arrival / 0.6f);
        art.Box(x, 1.34f, 0.48f, 1.1f + opening * 2.3f, 3.7f * (1 - opening),
            0.13f, Mix(glow, daylight, 0.40f), 0, Shape::Diamond);
    }
    if (!sprite) {
        art.Box(x, 1.05f * scaleY, 0.02f, 1.32f, 1.64f * scaleY, 0.83f, armor,
            fall * 0.18f + (boss.AttackPattern() == Pattern::Charge ? attack * 0.20f : 0.0f));
        art.Box(x, 2.02f * scaleY, -0.16f, 0.90f, 0.73f * scaleY, 0.71f, dark, 0, Shape::Bevel);
        art.Box(x, 1.98f * scaleY, -0.55f, 0.51f, 0.093f * scaleY, 0.13f, glow);
        art.Box(x, 1.21f * scaleY, -0.59f, 0.47f, 0.47f * scaleY, 0.13f, Mix(glow, white, wind * 0.55f), pi / 4);
        art.Box(x, 1.21f * scaleY, -0.67f, 0.25f, 0.32f * scaleY, 0.11f, white, 0, Shape::Diamond);
        if (kind == BossKind::Warden) {
            art.Box(x, 2.48f * scaleY, -0.42f, 0.48f, 0.57f * scaleY, 0.21f, gold, 0, Shape::Diamond);
        } else if (kind == BossKind::Matriarch) {
            art.Box(x, 2.66f * scaleY, -0.43f, 0.63f, 0.72f * scaleY, 0.19f, glow, 0, Shape::Taper);
        } else {
            art.Box(x, 1.43f * scaleY, 0.16f, 2.20f, 2.33f * scaleY, 0.40f, red, 0, Shape::Taper);
        }
        art.Box(x, 1.77f * scaleY, -0.51f, 0.37f, 0.22f * scaleY, 0.18f, Mix(armor, silver, 0.36f));
        for (float side : {-1.0f, 1.0f}) {
            art.Box(x + side * 0.77f, (1.58f + wind * 0.22f) * scaleY, -0.15f, 0.57f, 0.52f * scaleY,
                0.65f, armor, side * 0.29f);
            art.Box(x + side * (0.74f + attack * 0.18f), (0.81f + wind * 0.29f) * scaleY, -0.18f,
                0.35f, 1.09f * scaleY, 0.56f, armor, side * (-0.25f - wind * 0.35f + attack * 0.51f));
            art.Box(x + side * 0.34f, 0.31f * scaleY, -0.18f, 0.40f, 0.61f * scaleY, 0.47f, dark);
            art.Box(x + side * 0.39f, 2.48f * scaleY, -0.16f, 0.22f, 0.61f * scaleY, 0.34f, glow, side * -0.47f);
            art.Box(x + side * 0.46f, 1.36f * scaleY, -0.51f, 0.22f, 0.60f * scaleY, 0.17f,
                Mix(armor, glow, 0.34f), side * 0.32f);
            art.Box(x + side * 0.79f, (1.60f + wind * 0.22f) * scaleY, -0.53f, 0.16f, 0.16f * scaleY,
                0.11f, glow, pi / 4);
            if (kind == BossKind::Matriarch) {
                art.Box(x + side * 1.08f, 1.68f * scaleY, 0.12f, 0.30f, 1.58f * scaleY,
                    0.58f, glow, side * (0.64f + wind * 0.18f));
                art.Box(x + side * 1.24f, 2.26f * scaleY, 0.07f, 0.26f, 0.61f * scaleY, 0.33f, armor, side * 0.95f);
            }
            if (kind == BossKind::Regent) {
                art.Box(x + side * 0.51f, 1.60f * scaleY, -0.51f, 0.25f, 0.49f * scaleY, 0.18f, gold, side * 0.13f);
            }
        }
        if (kind == BossKind::Regent) {
            art.Box(x + 1.13f, 1.37f * scaleY, -0.41f, 0.26f, 2.38f * scaleY, 0.28f, silver, -0.55f + attack * 1.1f);
        }
    }
    if (sprite && state != BossState::Dead) {
        // Fixed-size, deterministic particle emission; visual only.
        const bool pulse = state == BossState::Transition || arrival < .55f;
        const bool impact = state == BossState::Active && boss.StateAge()<14 && !boss.UsesProjectiles();
        const unsigned count = pulse ? 16 : impact ? 12 : boss.Phase()>1 ? 6 : 0;
        for (unsigned i=0;i<count;++i) {
            const float age=std::fmod(time*(pulse?1.4f:.62f)+i*.187f,1.0f);
            const float angle=i*2.39996f+time*1.7f;
            const float radius=(pulse ? 1.05f : .63f)+age*(impact?2.0f:.52f);
            const float px=x+std::cos(angle)*radius;
            const float py=impact ? .11f+age*.53f : .16f+age*2.45f;
            const float size=(1-age)*.095f+.018f;
            auto particle=Mix(glow,daylight,.38f*(1-age));
            particle[3]=.40f+.52f*(1-age);
            art.Box(px,py,-.79f,size,size,.03f,particle,angle,Shape::EnergyShard);
        }
    }
    if (state == BossState::Tell || (state == BossState::Active && !boss.UsesProjectiles())) {
        const auto danger = boss.Danger();
        const float width = danger.right - danger.left;
        const float y = boss.AttackPattern() == Pattern::Shot ? 0.74f : boss.AttackPattern() == Pattern::Volley ? 0.52f
            : boss.AttackPattern() == Pattern::Cleave ? danger.bottom : 0.06f;
        const ArtColor tell = state == BossState::Tell ? Mix(gold, red, wind * 0.35f) : red;
        art.Box((danger.right + danger.left) * 0.5f, y, -0.76f, width, 0.065f + wind * 0.065f, 0.22f, tell);
        if (boss.AttackPattern() == Pattern::Volley) {
            art.Box((danger.right + danger.left) * 0.5f, 1.80f, -0.76f, width, 0.065f + wind * 0.065f, 0.22f, tell);
        }
        if (boss.AttackPattern() == Pattern::Cleave) {
            art.Box((danger.right + danger.left) * 0.5f, danger.top, -0.76f, width, 0.055f, 0.14f, tell);
        }
        for (int i = 0; i < 7; ++i) {
            const float marker = danger.left + (i + 0.5f) * width / 7.0f;
            art.Box(marker, y + 0.12f + wind * 0.09f, -0.84f, 0.18f, 0.16f, 0.11f, tell, pi / 4);
            if (sprite && state == BossState::Tell)
                art.Box(marker,y+.04f,-.80f,width/14,.044f,.03f,Mix(tell,white,.32f),0);
        }
    }
    for (const auto& shot : boss.Shots()) {
        if (!shot.active) continue;
        for (int i = 2; i >= 0; --i) {
            art.Box(shot.x - shot.direction * i * 0.18f, shot.y, -0.58f - i * 0.04f,
                shot.halfWidth * (1.85f - i * 0.32f), shot.halfHeight * (1.85f - i * 0.32f), 0.15f,
                Mix(glow, white, i == 0 ? 0.4f : 0), shot.halfWidth > 0.4f ? 0 : time * 9 + i, sprite ? Shape::Taper : Shape::Rectangle);
        }
    }
}

void SlashArt(StageArt& art, const Player& p)
{
    const auto& swing = p.Swing();
    const auto move = swing.Current();
    if (move == Move::None) return;
    const auto& data = swing.Data();
    if (swing.Age() < data.startup || swing.Age() >= data.startup + data.active + 6) return;
    const auto hit = swing.Hitbox(p.X(), p.Y(), p.Facing());
    const float t = static_cast<float>(swing.Age() - data.startup) / (data.active + 6);
    const ArtColor color = move == Move::Sweep ? teal : move == Move::Burst ? violet : gold;
#ifdef PHASE225_BASELINE
    if (move == Move::Burst) {
        for (int i = 0; i < 10; ++i) {
            const float theta = i * pi / 5 + t * 0.6f;
            art.Box(p.X() + std::cos(theta) * (0.45f + t * (data.reach - 0.61f)),
                p.Y() + 0.9f + std::sin(theta) * (0.28f + t * 0.64f),
                -0.88f, 0.39f, 0.18f, 0.12f, Mix(color, dark, t * 0.55f), theta + pi / 2, Shape::Diamond);
        }
        art.Box(p.X(), p.Y() + 0.52f + t * 0.35f, -0.86f, 0.24f + t * 0.23f,
            0.63f * (1 - t), 0.14f, Mix(color, white, 1 - t), pi / 4);
    } else {
        for (int i = 0; i < 8; ++i) {
            const float fraction = (i + 0.5f) / 8;
            const float arc = std::sin(pi * fraction);
            const float direction = move == Move::Slash2 ? -1.0f : 1.0f;
            art.Box(hit.left + fraction * (hit.right - hit.left),
                p.Y() + 0.70f + arc * (move == Move::Sweep ? 0.23f : 0.70f) + direction * (fraction - 0.5f) * 0.70f,
                -0.79f, (hit.right - hit.left) / 7 + 0.055f, 0.08f + 0.10f * arc, 0.16f,
                Mix(color, white, (1 - t) * arc * 0.60f), direction * (0.85f - 1.7f * fraction), Shape::Taper);
            if ((i & 1) == 0) {
                art.Box(hit.left + fraction * (hit.right - hit.left), p.Y() + 0.5f + arc * 0.32f,
                    -0.73f, 0.30f, 0.044f, 0.09f, Mix(dark, color, 0.52f + 0.21f * arc),
                    direction * (0.85f - 1.7f * fraction));
            }
        }
    }
#else
    if (move == Move::Sweep) {
        const float facing = static_cast<float>(p.Facing());
        const float reach = data.reach * (0.82f + 0.18f * Ease(t));
        const float crest = p.Y() + 0.93f;
        // Three bright, nested crescents distinguish K from the narrow J combo arcs.
        for (int layer = 0; layer < 3; ++layer) {
            const float width = reach * (1.0f - layer * 0.09f);
            const float height = 0.22f + layer * 0.10f;
            for (int i = 0; i < 13; ++i) {
                const float u = (i + 0.5f) / 13.0f;
                const float arc = std::sin(pi * u);
                const float x = p.X() + facing * (0.18f + width * u);
                const float y = crest + arc * (0.34f + layer * 0.08f);
                const float pulse = 0.78f + 0.22f * std::sin(t * pi + u * pi);
                auto tint = Mix(layer == 1 ? teal : silver, white,
                    layer == 1 ? 0.38f : 0.82f * pulse * arc);
                tint = Mix(dark, tint, 0.72f + 0.28f * (1.0f - t));
                art.Box(x, y, -0.61f + layer * 0.012f, width / 9.3f,
                    height * (0.35f + 0.65f * arc), 0.10f, tint,
                    facing * (0.78f - 1.56f * u), Shape::Taper);
            }
        }
        // A fast ground ring spreads from the casting point during the active swing.
        const float spread = 0.38f + 1.30f * Ease(t);
        for (int side = -1; side <= 1; ++side) {
            const float offset = side * 0.42f;
            art.Box(p.X() + facing * spread * 0.5f, p.Y() + 0.09f + std::abs(offset) * 0.06f,
                -0.60f, spread, 0.075f - std::abs(offset) * 0.035f, 0.08f,
                Mix(teal, white, side == 0 ? 0.72f : 0.24f), facing * side * 0.035f, Shape::Taper);
        }
        for (int i = 0; i < 7; ++i) {
            const float u = (i + 0.5f) / 7.0f;
            const float x = p.X() + facing * (0.25f + reach * u);
            const float y = crest + std::sin(pi * u) * 0.45f;
            art.Box(x - facing * (0.22f + 0.18f * t), y - 0.15f, -0.575f,
                0.34f, 0.035f, 0.06f, Mix(teal, white, 0.45f), facing * -0.20f, Shape::Taper);
        }
    } else if (move == Move::Burst) {
        for (int i = 0; i < 10; ++i) {
            const float theta = i * pi / 5 + t * 0.6f;
            art.Box(p.X() + std::cos(theta) * (0.45f + t * (data.reach - 0.61f)),
                p.Y() + 0.9f + std::sin(theta) * (0.28f + t * 0.64f),
                -0.88f, 0.39f, 0.18f, 0.12f, Mix(color, dark, t * 0.55f), theta + pi / 2, Shape::Diamond);
        }
        art.Box(p.X(), p.Y() + 0.52f + t * 0.35f, -0.86f, 0.24f + t * 0.23f,
            0.63f * (1 - t), 0.14f, Mix(color, white, 1 - t), pi / 4);
    } else {
        for (int i = 0; i < 8; ++i) {
            const float fraction = (i + 0.5f) / 8;
            const float arc = std::sin(pi * fraction);
            const float direction = move == Move::Slash2 ? -1.0f : 1.0f;
            art.Box(hit.left + fraction * (hit.right - hit.left),
                p.Y() + 0.70f + arc * (move == Move::Sweep ? 0.23f : 0.70f) + direction * (fraction - 0.5f) * 0.70f,
                -0.79f, (hit.right - hit.left) / 7 + 0.055f, 0.08f + 0.10f * arc, 0.16f,
                Mix(color, white, (1 - t) * arc * 0.60f), direction * (0.85f - 1.7f * fraction), Shape::Taper);
            if ((i & 1) == 0) {
                art.Box(hit.left + fraction * (hit.right - hit.left), p.Y() + 0.5f + arc * 0.32f,
                    -0.73f, 0.30f, 0.044f, 0.09f, Mix(dark, color, 0.52f + 0.21f * arc),
                    direction * (0.85f - 1.7f * fraction));
            }
        }
    }
#endif
}

void LSkillArt(StageArt& art, const VisualEvent& event, float age, float time)
{
#ifdef PHASE225_BASELINE
    (void)art;(void)event;(void)age;(void)time;
    return;
#else
    constexpr float mainLifetime = 3.0f;
    constexpr float fadeTail = 1.0f;
    constexpr float lifetime = mainLifetime + fadeTail;
    if (age < 0.0f || age >= lifetime || !art.Visible(event.x, event.y, 3.2f, 6.2f)) return;
    const float fade = 1.0f - Ease((age - mainLifetime) / fadeTail);
    // Stage the visual over four seconds: charge/rise for two, hold the
    // maximum blast for one, then fade the afterglow for one second.
    const float circleIn = Ease(age / 0.52f);
    const float circleFade = 1.0f - Ease((age - mainLifetime) / fadeTail);
    const float gather = 1.0f - Ease(age / 1.65f);
    const float pillar = Ease((age - 0.35f) / 1.65f)
        * (1.0f - Ease((age - mainLifetime) / 0.80f));
    const float blast = Ease((age - 0.80f) / 1.20f)
        * (1.0f - Ease((age - mainLifetime) / fadeTail));
    const float circleRadius = 0.42f + 1.15f * circleIn;
    const float rotation = time * 0.72f;
    // Procedural SDF sigils provide crisp engraved rings and rune ticks without a blurry bitmap.
    if (circleFade > 0.015f) {
        const float opacity = circleFade * (0.66f + 0.34f * circleIn);
        art.Box(event.x, event.y + 0.13f, -0.625f, circleRadius * 2.0f, circleRadius * 0.72f,
            0.045f, {0.62f, 0.45f, 0.92f, opacity}, rotation, Shape::MagicSigil);
        art.Box(event.x, event.y + 0.13f, -0.635f, circleRadius * 1.46f, circleRadius * 0.53f,
            0.038f, {0.90f, 0.70f, 0.30f, opacity * 0.82f}, -rotation * 1.34f, Shape::MagicSigil);
        art.Box(event.x, event.y + 0.13f, -0.59f, 0.12f + circleIn * 0.08f,
            0.12f + circleIn * 0.04f, 0.035f, {0.88f, 0.82f, 1.0f, circleFade * 0.72f}, pi/4, Shape::Diamond);
    }
    // Energy motes converge before the strike, then remain as a dim afterglow.
    for (int i = 0; i < 10; ++i) {
        const float phase = i * (2.0f * pi / 10.0f) + rotation * 1.7f;
        const float radius = 0.18f + 1.25f * gather + age * 0.30f;
        const float x = event.x + std::cos(phase) * radius;
        const float y = event.y + 0.35f + std::sin(phase) * radius * 0.62f;
        const float strength = (0.26f + 0.58f * gather) * fade;
        art.Box(x, y, -0.66f, 0.075f + 0.025f * strength, 0.11f + 0.035f * strength,
            0.045f, {i % 3 == 0 ? 0.92f : 0.58f, i % 3 == 0 ? 0.90f : 0.46f,
                1.0f, strength * 0.88f}, phase, Shape::EnergyShard);
    }
    if (pillar > 0.015f) {
        const float flicker = 0.90f + 0.10f * std::sin(time * 31.0f);
        const float bottom = event.y + 0.28f;
        constexpr std::array<float,5> offsets{-.30f,-.16f,0,.16f,.30f};
        for (std::size_t i=0;i<offsets.size();++i) {
            const float columnHeight=(4.35f+(i==2?0.75f:i%2==0?0.05f:0.42f))*pillar;
            const float width=(i==2?.48f:i%2==0?.23f:.33f)*pillar;
            const float centerY=bottom+columnHeight*.5f;
            const float glow=i==2?1.0f:i%2==0?.84f:.96f;
            const ArtColor ice{.86f,.82f,1.0f,1.0f};
            const auto beam=i==2?Mix(white,ice,.28f):Mix(violet,ice,i%2==0?.54f:.78f);
            const float opacity = pillar * flicker * (i == 2 ? 0.92f : 0.67f);
            art.Box(event.x+offsets[i],centerY,-0.665f,width,columnHeight,0.045f,
                {beam[0], beam[1], beam[2], opacity},offsets[i]*.05f,Shape::EnergyBeam);
        }
    }
    if (blast > 0.015f) {
        const float radius = 0.34f + 2.35f * Ease((age - 0.80f) / 1.20f);
        for (int i = 0; i < 12; ++i) {
            const float angle = i * (2.0f * pi / 12.0f) + rotation * 0.55f;
            const float x = event.x + std::cos(angle) * radius;
            const float y = event.y + 0.80f + std::sin(angle) * radius * 0.70f;
            const ArtColor burst=Mix(violet,white,i%3==0?.72f:.18f);
            art.Box(x, y, -0.67f, 0.18f * blast + 0.035f, 0.075f * blast + 0.025f,
                0.055f, {burst[0], burst[1], burst[2], blast * 0.92f}, angle, Shape::EnergyShard);
        }
        art.Box(event.x, event.y + 0.20f, -0.675f, radius * 2.0f,
            0.42f * radius, 0.055f, {0.83f, 0.70f, 1.0f, blast * 0.88f}, rotation * 0.35f, Shape::MagicSigil);
        // A second, softer ring makes the expanding blast readable before it reaches
        // full size, without changing the hit event or the one-second skill cooldown.
        art.Box(event.x, event.y + 0.20f, -0.674f, radius * 1.54f,
            0.31f * radius, 0.052f, {0.96f, 0.82f, 1.0f, blast * 0.52f}, -rotation * 0.22f, Shape::MagicSigil);
    }
    const float moteFade = 1.0f - Ease((age - mainLifetime) / fadeTail);
    if (moteFade > 0.01f) {
        for (int i = 0; i < 12; ++i) {
            const float phase = i * (2.0f * pi / 12.0f) + time * (0.5f + i % 3 * 0.12f);
            const float rise = std::max(0.0f, age - 0.80f);
            const float radius = 0.48f + rise * (1.2f + (i % 4) * 0.28f);
            const float x = event.x + std::cos(phase) * radius;
            const float y = event.y + 0.38f + std::sin(phase) * radius * 0.55f + rise * (1.0f + i % 3 * 0.35f);
            const float size = (0.10f + (i % 3) * 0.025f) * (0.52f + 0.48f * moteFade);
            art.Box(x, y, -0.50f, size, size * 1.65f, 0.04f,
            {i % 4 == 0 ? 0.94f : 0.62f, i % 4 == 0 ? 0.91f : 0.48f, 1.0f, moteFade * 0.83f},
            phase, Shape::EnergyShard);
        }
    }
#endif
}

void CharacterSparkles(StageArt& art, const Player& player, unsigned landingTicks, unsigned quality, float time)
{
    if (player.State() == PlayerState::Dead) return;
    quality = (std::min)(quality, 2u);
    constexpr unsigned ambientCounts[]{2, 4, 6};
    constexpr unsigned motionCounts[]{3, 5, 7};
    const unsigned ambientCount = ambientCounts[quality];
    const float pulse = 0.60f + 0.40f * std::sin(time * 2.2f);
    const auto sparkle = [&](float x, float y, float size, ArtColor color, float angle) {
        auto halo = color;
        halo[3] *= 0.78f;
        art.Box(x, y, -0.72f, size * 1.72f, size * 1.72f, 0.025f, halo, angle, Shape::CharacterSparkleGlow);
        art.Box(x, y, -0.71f, size, size * 1.35f, 0.025f, color, angle, Shape::StarSpark);
    };
    for (unsigned i = 0; i < ambientCount; ++i) {
        const float phase = time * (0.8f + 0.09f * i) + i * (2.0f * pi / ambientCount);
        const float x = player.X() + std::cos(phase) * (1.03f + 0.08f * (i % 2));
        const float y = player.Y() + 0.42f + (i % 3) * 0.52f + std::sin(phase * 1.4f) * 0.08f;
        const bool pale = i % 3 == 0;
        const float size = 0.25f + 0.045f * (0.5f + 0.5f * std::sin(phase * 2.0f));
        sparkle(x, y, size,
            pale ? ArtColor{1.0f, 0.91f, 0.98f, 0.64f + 0.24f * pulse}
                 : ArtColor{1.0f, 0.27f, 0.60f, 0.76f + 0.18f * pulse}, phase * 0.25f);
    }

    if (player.State() == PlayerState::Run || player.State() == PlayerState::Dodge) {
        const unsigned count = motionCounts[quality];
        for (unsigned i = 0; i < count; ++i) {
            const float age = std::fmod(time * 1.8f + i * 0.19f, 1.0f);
            const float alpha = (1.0f - static_cast<float>(i) / (count + 1.0f)) * (0.55f + 0.40f * std::sin(pi * age));
            const float x = player.X() - player.Facing() * (0.66f + 0.34f * i + 0.06f * std::sin(time * 4 + i));
            const float y = player.Y() + 0.20f + 0.17f * (i % 3) + 0.24f * age;
            const float size = 0.24f + 0.045f * (1.0f - age);
            sparkle(x, y, size,
                i % 2 == 0 ? ArtColor{1.0f, 0.31f, 0.63f, std::max(alpha, 0.70f)}
                           : ArtColor{1.0f, 0.93f, 0.99f, std::max(alpha * 0.90f, 0.62f)},
                time * 0.9f + i);
        }
    }
    if (player.State() == PlayerState::Jump || player.State() == PlayerState::Fall) {
        const unsigned count = motionCounts[quality] - 1;
        for (unsigned i = 0; i < count; ++i) {
            const float phase = i * (2.0f * pi / count) + time * 1.4f;
            const float size = 0.19f + 0.035f * (0.5f + 0.5f * std::sin(phase));
            sparkle(player.X() + std::cos(phase) * (0.66f + 0.12f * (i % 2)),
                player.Y() + 0.08f + std::sin(phase) * 0.08f, size,
                i % 2 == 0 ? ArtColor{1.0f, 0.31f, 0.64f, 0.88f} : ArtColor{1.0f, 0.93f, 0.99f, 0.80f}, phase);
        }
    }
    if (landingTicks > 0) {
        const float progress = 1.0f - landingTicks / 14.0f;
        const unsigned count = motionCounts[quality];
        for (unsigned i = 0; i < count; ++i) {
            const float side = i % 2 == 0 ? -1.0f : 1.0f;
            const float band = 0.54f + 0.12f * (i / 2) + progress * 0.38f;
            const float alpha = (1.0f - progress * 0.76f) * (0.72f - 0.05f * (i / 2));
            const float size = 0.18f * (1.0f - progress * 0.30f);
            sparkle(player.X() + side * band, player.Y() + 0.10f + progress * (0.08f + 0.04f * (i % 3)),
                size, i % 3 == 0 ? ArtColor{1.0f, 0.91f, 0.98f, alpha}
                    : ArtColor{1.0f, 0.30f, 0.62f, alpha}, side * (0.25f + progress * 0.20f));
        }
    }
}

void Digits(StageArt& art, int value, float x, float y, ArtColor color)
{
    constexpr unsigned masks[]{0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    constexpr float sx[]{0, 0.086f, 0.086f, 0, -0.086f, -0.086f, 0};
    constexpr float sy[]{0.16f, 0.085f, -0.085f, -0.16f, -0.085f, 0.085f, 0};
    const int digits = value >= 100 ? 3 : value >= 10 ? 2 : 1;
    int divisor = digits == 3 ? 100 : digits == 2 ? 10 : 1;
    for (int index = 0; index < digits; ++index) {
        const unsigned mask = masks[value / divisor % 10];
        divisor /= 10;
        for (int i = 0; i < 7; ++i) {
            if ((mask & (1u << i)) == 0) continue;
            const bool horizontal = i == 0 || i == 3 || i == 6;
            art.Box(x + (index - (digits - 1) * 0.5f) * 0.24f + sx[i], y + sy[i],
                -1.45f, horizontal ? 0.15f : 0.044f, horizontal ? 0.042f : 0.13f, 0.06f, color);
        }
    }
}

void DropArt(StageArt& art, const WorldDrop& drop, ItemKind kind, Rarity rarity, float time)
{
    const float bob = 0.035f * std::sin(time * 3.2f + drop.x * 2.1f);
    const float x = drop.x, y = drop.y + bob;
    const auto tint = kind == ItemKind::Currency || rarity == Rarity::Heroic ? gold
        : kind == ItemKind::Potion ? teal : rarity == Rarity::Rare ? violet : silver;
    art.Box(x, drop.y + 0.025f, -0.60f, 0.34f, 0.075f, 0.06f, Mix(dark, tint, 0.35f));
    art.Box(x, y + 0.20f, -0.585f, 0.43f, 0.43f, 0.08f, Mix(dark, tint, 0.16f), pi / 4, Shape::Diamond);
    switch (kind) {
    case ItemKind::Currency:
        art.Box(x, y + 0.20f, -0.56f, 0.22f, 0.22f, 0.06f, Mix(tint, white, 0.32f), pi / 4, Shape::Diamond);
        art.Box(x, y + 0.20f, -0.545f, 0.075f, 0.075f, 0.04f, white, 0, Shape::Diamond);
        break;
    case ItemKind::Potion:
        art.Box(x, y + 0.15f, -0.56f, 0.19f, 0.24f, 0.06f, Mix(tint, white, 0.20f), 0, Shape::Round);
        art.Box(x, y + 0.31f, -0.55f, 0.12f, 0.075f, 0.05f, silver, 0, Shape::Rectangle);
        art.Box(x, y + 0.15f, -0.535f, 0.08f, 0.16f, 0.04f, Mix(tint, white, 0.62f));
        break;
    case ItemKind::Weapon:
        art.Box(x, y + 0.20f, -0.56f, 0.095f, 0.33f, 0.06f, Mix(tint, white, 0.46f), -0.58f, Shape::Taper);
        art.Box(x, y + 0.09f, -0.545f, 0.21f, 0.055f, 0.04f, gold, -0.58f);
        art.Box(x - 0.12f, y + 0.06f, -0.54f, 0.07f, 0.13f, 0.04f, dark, -0.58f);
        break;
    case ItemKind::Armor:
        art.Box(x, y + 0.19f, -0.56f, 0.25f, 0.29f, 0.06f, tint, 0, Shape::Bevel);
        art.Box(x, y + 0.04f, -0.545f, 0.22f, 0.08f, 0.04f, Mix(tint, white, 0.38f), 0, Shape::Taper);
        art.Box(x, y + 0.22f, -0.53f, 0.07f, 0.20f, 0.035f, gold);
        break;
    case ItemKind::Accessory:
        art.Box(x, y + 0.20f, -0.56f, 0.20f, 0.20f, 0.06f, tint, pi / 4, Shape::Diamond);
        art.Box(x, y + 0.20f, -0.54f, 0.10f, 0.10f, 0.04f, Mix(tint, white, 0.76f), pi / 4, Shape::Diamond);
        break;
    }
}

float EventAge(const VisualEvent& event, unsigned tick, float terminal)
{
    return static_cast<float>(tick - event.tick) / 120 + terminal;
}

void Effects(StageArt& art, const Stage& stage, float terminal, float time, unsigned effectQuality,
    PlayerEffects playerEffects, const LHighlightOverride* lHighlight)
{
    const auto& player = stage.GetPlayer();
    const bool knightEffects = playerEffects == PlayerEffects::Knight;
    if (knightEffects) CharacterSparkles(art, player, stage.LandingTicks(), effectQuality, time);
    if (knightEffects && player.State() == PlayerState::Dodge) {
        for (int i = 1; i <= 3; ++i) {
            art.Box(player.X() - 0.19f * i * player.Facing(), player.Y() + 0.36f, 0.06f + i * 0.06f,
                0.24f, 0.56f - i * 0.10f, 0.14f, Mix(teal, dark, i * 0.22f), player.Facing() * -0.65f);
        }
    }
    if (knightEffects && stage.LandingTicks() > 0) {
        const float progress = 1 - stage.LandingTicks() / 14.0f;
        for (float side : {-1.0f, 1.0f}) {
            art.Box(player.X() + side * (0.30f + progress * 0.43f), player.Y() + 0.12f + progress * 0.09f,
                -0.47f, 0.23f, 0.095f * (1 - progress), 0.12f, Mix(gold, dark, progress), side * 0.25f);
        }
    }
    for (const auto& e : stage.VisualEvents()) {
        if (!e.used) continue;
        if (!knightEffects && (e.kind == VisualEventKind::SkillK || e.kind == VisualEventKind::SkillL)) continue;
        if (e.kind == VisualEventKind::SkillL && lHighlight && lHighlight->active) continue;
        const float age = EventAge(e, stage.ElapsedTicks(), terminal);
#ifndef PHASE225_BASELINE
        if (e.kind == VisualEventKind::SkillL) {
            constexpr float visualLifetime = 4.0f;
            unsigned newerActiveCasts = 0;
            for (const auto& candidate : stage.VisualEvents()) {
                if (!candidate.used || candidate.kind != VisualEventKind::SkillL) continue;
                const float candidateAge = EventAge(candidate, stage.ElapsedTicks(), terminal);
                if (candidateAge >= 0.0f && candidateAge < visualLifetime && candidateAge < age)
                    ++newerActiveCasts;
            }
            // The one-second gameplay cooldown allows four effects to overlap.
            // Keep only the two newest visual layers to protect clarity and batch capacity.
            if (newerActiveCasts >= 2) continue;
            LSkillArt(art, e, age, time);
            continue;
        }
        if (e.kind == VisualEventKind::SkillK) {
            constexpr float lifetime = 46.0f / 120.0f;
            if (age < 0 || age >= lifetime) continue;
            const float fade = 1.0f - Ease(age / lifetime);
            for (int i = 0; i < 8; ++i) {
                const float u = (i + 0.5f) / 8.0f;
                const float arc = std::sin(pi * u);
                const float x = e.x + e.facing * (0.32f + u * 2.7f);
                const float y = e.y + 0.88f + arc * 0.48f + age * (0.25f + i * 0.035f);
                art.Box(x, y, -0.575f, 0.09f * fade + 0.025f, 0.16f * fade + 0.035f,
                    0.04f, Mix(dark, i % 3 == 0 ? white : teal, 0.65f * fade), e.facing * -0.22f, Shape::Diamond);
            }
            continue;
        }
#else
        if(e.kind==VisualEventKind::SkillL || e.kind==VisualEventKind::SkillK) continue;
#endif
        if (age > 0.60f) continue;
        if (!art.Visible(e.x, e.y, 3.1f, 3.6f)) continue;
        if (e.kind == VisualEventKind::LevelUp) {
            const float fade = 1 - age / 0.60f;
            art.Box(e.x, e.y + 0.22f + age, -0.95f, 0.18f + age * 0.38f, 1.15f * fade, 0.09f,
                Mix(dark, gold, 0.58f + fade * 0.30f));
            for (int i = 0; i < 8; ++i) {
                const float angle = i * pi / 4 + age * 3;
                art.Box(e.x + std::cos(angle) * (0.30f + age), e.y + i * 0.16f + age * 2,
                    -0.98f, 0.15f * fade, 0.32f * fade, 0.10f, Mix(gold, white, fade), angle, Shape::Diamond);
            }
            continue;
        }
        const bool boss = e.kind == VisualEventKind::BossArrival || e.kind == VisualEventKind::BossDefeat;
        const auto color = e.kind == VisualEventKind::PlayerHit ? red : boss ? violet : gold;
        if (e.damage > 0) {
            const int damage = (std::min)(e.damage, 999);
            const float y = e.y + 0.36f + age * 1.25f;
            art.Box(e.x, y, -1.37f, damage >= 100 ? 0.76f : damage >= 10 ? 0.53f : 0.30f,
                0.43f, 0.073f, Mix(dark, color, 0.13f));
            Digits(art, damage, e.x, y, Mix(color, white, 0.52f));
        }
        if (!boss && age > 0.27f) continue;
        const int sparks = boss ? 12 : 7;
        for (int i = 0; i < sparks; ++i) {
            const float angle = i * (2 * pi / sparks);
            const float spread = 0.21f + age * (boss ? 4.6f : 3.1f);
            const float size = (boss ? 0.28f : 0.17f) * (1 - age);
            art.Box(e.x + std::cos(angle) * spread, e.y + std::sin(angle) * spread - age * age,
                -0.98f, size, size * 0.53f, 0.13f, Mix(color, white, 0.26f), angle + time, Shape::Diamond);
        }
        if (e.kind == VisualEventKind::Hit && age < 0.16f) {
            const float impact = 1.0f - Ease(age / 0.16f);
            const float radius = 0.20f + age * (boss ? 8.0f : 5.2f);
            for (int ring = 0; ring < 2; ++ring) {
                art.Box(e.x, e.y + 0.08f, -0.62f + ring * 0.01f,
                    radius * (2.0f - ring * 0.45f), 0.12f * impact + 0.025f, 0.05f,
                    Mix(dark, ring == 0 ? white : gold, impact * (0.80f - ring * 0.22f)));
            }
        }
    }
    if (knightEffects && lHighlight && lHighlight->active)
        LSkillArt(art, lHighlight->event, lHighlight->age, lHighlight->time);
}
}

bool StageArt::Visible(float x, float y, float horizontal, float vertical) const noexcept
{
    return std::abs(x - cameraX) <= halfWidth + horizontal && std::abs(y - cameraY) <= span * 0.5f + vertical;
}

void PracticeLHighlightController::Reset() noexcept
{
    haveBaselineEvent_ = false;
    baselineEventTick_ = armTick_ = eventTick_ = phaseTick_ = lastObservedTick_ = 0;
    stage_ = nullptr;
    heldAge_ = 0.0f;
    event_ = {};
    state_ = State::Off;
}

void PracticeLHighlightController::Toggle(const Stage& stage) noexcept
{
    if (stage_ != &stage) Reset();
    stage_ = &stage;
    const unsigned now = stage.ElapsedTicks();
    switch (state_) {
    case State::Off:
        armTick_ = now;
        haveBaselineEvent_ = false;
        for (const auto& event : stage.VisualEvents()) {
            if (!event.used || event.kind != VisualEventKind::SkillL) continue;
            if (!haveBaselineEvent_ || event.tick > baselineEventTick_) {
                baselineEventTick_ = event.tick;
                haveBaselineEvent_ = true;
            }
        }
        state_ = State::Armed;
        break;
    case State::Armed:
    case State::Rising:
        Reset();
        break;
    case State::Frozen:
        phaseTick_ = now;
        state_ = State::Resuming;
        break;
    case State::Resuming:
        heldAge_ += static_cast<float>(now - phaseTick_) / 120.0f;
        phaseTick_ = now;
        state_ = State::Frozen;
        break;
    }
}

LHighlightOverride PracticeLHighlightController::Update(const Stage& stage) noexcept
{
    constexpr float peakAge = 0.52f;
    constexpr float visualLifetime = 4.0f;
    const unsigned now = stage.ElapsedTicks();
    if (stage_ != &stage) Reset();
    stage_ = &stage;
    if (now < lastObservedTick_) Reset();
    stage_ = &stage;
    lastObservedTick_ = now;
    if (state_ == State::Armed) {
        const VisualEvent* next = nullptr;
        for (const auto& candidate : stage.VisualEvents()) {
            if (!candidate.used || candidate.kind != VisualEventKind::SkillL
                || candidate.tick < armTick_
                || (haveBaselineEvent_ && candidate.tick == baselineEventTick_)) continue;
            if (!next || candidate.tick < next->tick) next = &candidate;
        }
        if (next) {
            event_ = *next;
            eventTick_ = next->tick;
            phaseTick_ = eventTick_;
            state_ = State::Rising;
        }
    }

    float age = 0.0f;
    switch (state_) {
    case State::Off:
    case State::Armed:
        return {};
    case State::Rising:
        age = static_cast<float>(now - eventTick_) / 120.0f;
        if (age >= peakAge) {
            heldAge_ = peakAge;
            phaseTick_ = now;
            state_ = State::Frozen;
            age = heldAge_;
        }
        break;
    case State::Frozen:
        age = heldAge_;
        break;
    case State::Resuming:
        age = heldAge_ + static_cast<float>(now - phaseTick_) / 120.0f;
        if (age >= visualLifetime) {
            Reset();
            return {};
        }
        break;
    }
    return {true, event_, age, static_cast<float>(eventTick_) / 120.0f + age};
}

void StageArt::Box(float x, float y, float z, float w, float h, float d, ArtColor color, float angle, ArtShape shape)
{
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        !std::isfinite(w) || !std::isfinite(h) || !std::isfinite(d) || !std::isfinite(angle) ||
        w <= 0 || h <= 0 || d <= 0 ||
        !std::all_of(color.begin(), color.end(), [](float channel) { return std::isfinite(channel); })) return;
    const float rotatedExtent = angle == 0 ? 0.0f : (w + h) * 0.5f;
    if (!Visible(x, y, (std::max)(rotatedExtent, w * 0.5f),
        (std::max)(rotatedExtent, h * 0.5f))) return;
    if (count >= Capacity) {
        if (overflow < (std::numeric_limits<std::size_t>::max)()) ++overflow;
        return;
    }
    boxes[count++] = {x, y, z, w, h, d, angle, color, shape};
}

StageArt ComposeStageArt(const Stage& stage, float aspect, float terminalSeconds, bool title, bool playerSprite,
    bool forestTexture, bool customLandscape, unsigned enemySprites, bool guardianSprite, bool worldHud,
    unsigned effectQuality, PlayerEffects playerEffects, const LHighlightOverride* lHighlight)
{
    StageArt art;
    const float time = stage.ElapsedTicks() / 120.0f + terminalSeconds;
    const bool arena = stage.Area() == Region::Arena || stage.Area() == Region::Cleared;
    float shake = 0, flash = 0, arrival = 1, defeat = stage.Area() == Region::Cleared ? 1.0f : 0.0f;
    for (const auto& e : stage.VisualEvents()) {
        if (!e.used) continue;
        const float age = EventAge(e, stage.ElapsedTicks(), terminalSeconds);
        if (e.kind == VisualEventKind::BossArrival) arrival = age;
        if (e.kind == VisualEventKind::BossDefeat) defeat = age;
        if (e.kind == VisualEventKind::Hit && arena) flash = (std::max)(flash, 0.78f * (1 - Ease(age / 0.12f)));
        if (e.kind == VisualEventKind::PlayerHit || e.kind == VisualEventKind::BossDefeat) {
            shake = (std::max)(shake, (e.kind == VisualEventKind::BossDefeat ? 0.16f : 0.085f) * (1 - Ease(age / 0.24f)));
        } else if (e.kind == VisualEventKind::Hit) {
            const float strength = std::clamp(e.damage / 90.0f, 0.0f, 1.0f);
            shake = (std::max)(shake, (0.012f + strength * 0.035f) * (1 - Ease(age / 0.11f)));
        }
    }
    if (guardianSprite && stage.GetBoss().State()==BossState::Active && !stage.GetBoss().UsesProjectiles()) {
        const float impact=stage.GetBoss().StateAge()*static_cast<float>(Stage::Step);
        shake=std::max(shake,.095f*(1-Ease(impact/.13f)));
    }
    art.cameraX = stage.CameraX();
    art.cameraY = stage.CameraY();
    if (shake > 0) {
        art.cameraX += std::sin(time * 84) * shake;
        art.cameraY += std::cos(time * 67) * shake * 0.55f;
    }
    art.span = (std::max)(9.0f, 12.0f / aspect);
    art.halfWidth = art.span * aspect * 0.5f;
    const auto location = stage.Layout().id;
    constexpr ArtColor skies[]{{0.52f, 0.74f, 0.85f, 1}, {0.50f, 0.72f, 0.55f, 1}, {0.76f, 0.62f, 0.52f, 1}};
    art.sky = skies[static_cast<std::size_t>(location)];
    if (arena) art.sky = Mix(art.sky, {0.39f, 0.45f, 0.61f, 1}, 0.25f);
    if (playerEffects == PlayerEffects::Flora)
        art.sky = {0.66f, 0.83f, 0.91f, 1};
    const float pose = stage.PoseTicks() / 120.0f + terminalSeconds;
    if (!playerSprite) Warrior(art, stage, time, pose);
    Monsters(art, stage, time, enemySprites);
    if (stage.Area() == Region::Field || stage.Area() == Region::Arena) {
        const float gate = stage.Area() == Region::Field ? stage.Layout().fieldGate : stage.Layout().arenaGate;
        art.Box(gate, 1.83f, 0.24f, 0.31f, 3.67f, 0.52f, dark);
        art.Box(gate, 1.83f, -0.09f, 0.09f, 3.45f, 0.19f, arena ? violet : gold);
        art.Box(gate, 2.35f, -0.27f, 0.44f, 0.44f, 0.14f, arena ? violet : gold, pi / 4);
    }
    if (arena) BossArt(art, stage, time, defeat, arrival, flash,guardianSprite);
    if (!title && worldHud) {
        const float left = art.cameraX - art.halfWidth, top = art.cameraY + art.span * 0.5f;
        const auto& player = stage.GetPlayer();
        Gauge(art, left + 1.65f, top - 0.42f, -4.0f, 2.72f, 0.24f, Fraction(player.Hp()), teal);
        Gauge(art, left + 0.98f, top - 0.74f, -4.0f, 1.24f, 0.095f,
            1 - static_cast<float>(player.SweepCooldown()) / player.SweepCooldownTotal(), teal);
        Gauge(art, left + 2.34f, top - 0.74f, -4.0f, 1.24f, 0.095f,
            1 - static_cast<float>(player.BurstCooldown()) / player.BurstCooldownTotal(), violet);
        const auto& growth = player.Progress();
        const float xp = growth.Needed() == 0 ? 1.0f
            : static_cast<float>(growth.Experience()) / growth.Needed();
        Gauge(art, left + 1.65f, top - 0.97f, -4.0f, 2.72f, 0.12f, xp, gold);
        if (arena) {
            const auto& boss = stage.GetBoss();
            const ArtColor bossTone = boss.Phase() == 1 ? violet : boss.Phase() == 2 ? gold : red;
            Gauge(art, art.cameraX, top - 1.00f, -4.0f, 5.6f, 0.31f, Fraction(boss.Hp()), bossTone);
            for (float marker : {-0.92f, 0.92f}) {
                art.Box(art.cameraX + marker, top - 1.00f, -4.1f, 0.045f, 0.24f, 0.03f, dark);
            }
            for(int phase=1;phase<=3;++phase) {
                if (!guardianSprite && phase!=2) continue;
                art.Box(art.cameraX+(phase-2)*.32f, top-.70f,-4.05f,.19f,.19f,.05f,
                    guardianSprite && phase!=boss.Phase() ? dark : bossTone,0,Shape::Diamond);
            }
        }
    }
    if (!playerSprite && playerEffects == PlayerEffects::Knight) SlashArt(art, stage.GetPlayer());
    Effects(art, stage, terminalSeconds, time, effectQuality, playerEffects, lHighlight);
    for (const auto& drop : stage.Drops()) {
        if (drop.item.Empty()) continue;
        const auto& item = Describe(drop.item.id);
#ifdef PHASE225_BASELINE
        const auto color = item.kind == ItemKind::Currency || item.rarity == Rarity::Heroic ? gold
            : item.kind == ItemKind::Potion ? teal : item.rarity == Rarity::Rare ? violet : white;
        const float size = item.kind == ItemKind::Currency ? 0.21f : 0.29f;
        art.Box(drop.x, drop.y, -0.70f, size, size, 0.15f, color, pi / 4);
#else
        DropArt(art, drop, item.kind, item.rarity, time);
#endif
    }
    if (!customLandscape && (!forestTexture || location != StageId::Forest)) {
        if (playerEffects == PlayerEffects::Flora) {
            FloraGarden(art, stage, time);
        } else {
            Terrain(art, stage, arena);
            Background(art, stage, arena, title, time);
        }
    }
    return art;
}



