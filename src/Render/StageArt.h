#pragma once

#include "../Game/Stage.h"
#include "../../assets/shaders/StageCapacity.h"

#include <array>
#include <cstddef>

using ArtColor = std::array<float, 4>;
enum class ArtShape { Rectangle, Bevel, Round, Taper, Diamond, MagicSigil, EnergyBeam, EnergyShard, StarSpark, CharacterSparkleGlow };

struct ArtBox {
    float x, y, z, width, height, depth, angle;
    ArtColor color;
    ArtShape shape = ArtShape::Rectangle;
};

struct StageArt {
    // Includes simultaneous combat events, a full drop array and the widest terrain view.
    static constexpr std::size_t Capacity = ECLIPSE_STAGE_CAPACITY;
    std::array<ArtBox, Capacity> boxes{};
    std::size_t count = 0;
    std::size_t overflow = 0;
    float cameraX = 0, cameraY = 0, span = 0;
    ArtColor sky{};

    void Box(float x, float y, float z, float w, float h, float d, ArtColor color, float angle = 0,
        ArtShape shape = ArtShape::Rectangle);
    std::size_t BoundedCount() const noexcept { return count < Capacity ? count : Capacity; }
    float halfWidth = 0;
    bool Visible(float x, float y, float horizontal, float vertical) const noexcept;
};

enum class PlayerEffects { Knight, Flora };

struct LHighlightOverride {
    bool active = false;
    VisualEvent event{};
    float age = 0.0f;
    float time = 0.0f;
};

class PracticeLHighlightController {
public:
    enum class State { Off, Armed, Rising, Frozen, Resuming };

    void Toggle(const Stage& stage) noexcept;
    void Reset() noexcept;
    LHighlightOverride Update(const Stage& stage) noexcept;
    State CurrentState() const noexcept { return state_; }

private:
    bool haveBaselineEvent_ = false;
    unsigned baselineEventTick_ = 0;
    unsigned armTick_ = 0;
    unsigned eventTick_ = 0;
    unsigned phaseTick_ = 0;
    unsigned lastObservedTick_ = 0;
    const Stage* stage_ = nullptr;
    float heldAge_ = 0.0f;
    VisualEvent event_{};
    State state_ = State::Off;
};

StageArt ComposeStageArt(const Stage& stage, float aspect, float terminalSeconds = 0, bool title = false,
    bool playerSprite = false, bool forestTexture = false, bool customLandscape = false, unsigned enemySprites = 0,
    bool guardianSprite = false, bool worldHud = true, unsigned effectQuality = 1,
    PlayerEffects playerEffects = PlayerEffects::Knight, const LHighlightOverride* lHighlight = nullptr);



