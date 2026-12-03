#pragma once

#include <array>
#include "StageData.h"
#include "Equipment.h"
#include "Growth.h"

struct PlayerInput {
    int move = 0;
    bool jumpPressed = false;
    bool attack = false;
    bool dodge = false;
    bool sweep = false;
    bool burst = false;
    bool practice = false;
    bool attackHeld = false;
    bool sweepHeld = false;
    bool burstHeld = false;
};

enum class PlayerState { Idle, Run, Jump, Fall, Attack, Dodge, Hit, Dead };

class Player {
public:
    static constexpr float HalfWidth = 0.42f;
    static constexpr float Height = 1.50f;
    using Platforms = ::Platforms;

    explicit Player(float spawn = -8.0f, Growth growth = {}) : x_(spawn), growth_(growth)
    {
        RefreshMaximumHealth();
        health_.Restore();
    }

    void Update(float dt, PlayerInput input, const Platforms& platforms);
    bool TakeHit(int damage);
    void RestoreHealth() noexcept { health_.Restore(); }
    bool Heal(int amount) noexcept { return health_.Heal(amount); }
    void ApplyEquipment(Stats bonus) noexcept
    {
        equipmentBonus_ = bonus;
        RefreshMaximumHealth();
    }
    int AttackPower(int base) const noexcept { return base + equipmentBonus_.attack + growth_.Bonuses().attack; }
    int Defense() const noexcept { return equipmentBonus_.defense + growth_.Bonuses().defense; }
    const Growth& Progress() const noexcept { return growth_; }
    bool AwardExperience(int amount) noexcept;
    UpgradeResult Upgrade(Skill skill) noexcept { return growth_.Upgrade(skill); }

    float X() const noexcept { return x_; }
    float Y() const noexcept { return y_; }
    float VerticalSpeed() const noexcept { return verticalSpeed_; }
    int Facing() const noexcept { return facing_; }
    bool Grounded() const noexcept { return grounded_; }
    const Health& Hp() const noexcept { return health_; }
    PlayerState State() const noexcept { return state_; }
    Attack& Swing() noexcept { return attack_; }
    const Attack& Swing() const noexcept { return attack_; }
    bool Invulnerable() const noexcept { return invulnerable_ > 0 || dodge_ > 8; }
    int SweepCooldown() const noexcept { return sweepCooldown_; }
    int BurstCooldown() const noexcept { return burstCooldown_; }
    int SweepCooldownTotal() const noexcept { return sweepCooldownTotal_; }
    int BurstCooldownTotal() const noexcept { return burstCooldownTotal_; }
    Box Hurtbox() const noexcept { return {x_ - HalfWidth, y_, x_ + HalfWidth, y_ + Height}; }

private:
    void MoveBody(float dt, float speed, bool jump, const Platforms& platforms);
    void StartAttack(Move move) noexcept { attack_.Start(move, SkillMove(move, growth_.Rank(SkillFor(move)))); }
    void RefreshMaximumHealth() noexcept { health_.SetMaximum(100 + equipmentBonus_.health + growth_.Bonuses().health); }

    float x_;
    float y_ = 0.0f;
    float verticalSpeed_ = 0.0f;
    int facing_ = 1;
    bool grounded_ = true;
    Health health_{100};
    Stats equipmentBonus_;
    Growth growth_;
    Attack attack_;
    PlayerState state_ = PlayerState::Idle;
    bool comboQueued_ = false;
    bool comboQueuedByHold_ = false;
    int dodge_ = 0;
    int hurt_ = 0;
    int invulnerable_ = 0;
    int sweepCooldown_ = 0;
    int burstCooldown_ = 0;
    int sweepCooldownTotal_ = SkillCooldown(Skill::Sweep, 0);
    int burstCooldownTotal_ = SkillCooldown(Skill::Burst, 0);
};

enum class Region { Training, Field, Passage, Arena, Cleared };
enum class VisualEventKind { Hit, PlayerHit, BossArrival, BossDefeat, LevelUp, SkillK, SkillL };

struct VisualEvent {
    VisualEventKind kind = VisualEventKind::Hit;
    unsigned tick = 0;
    float x = 0;
    float y = 0;
    int damage = 0;
    bool used = false;
    int facing = 1;
};

struct WorldDrop {
    ItemStack item;
    float x = 0, y = 0;
    bool bossReward = false;
};

enum class ItemResult { None, PickedUp, BagFull, GroundFull, NoNearby, Equipped, Unequipped,
    Consumed, HealthFull, Discarded };

struct ItemNotice {
    ItemResult result = ItemResult::None;
    ItemStack item{};
    unsigned tick = 0;
};

class Stage {
public:
    static constexpr std::size_t DropCapacity = 64;
    static constexpr unsigned AllRewards = 0b111;
    using GroundItems = std::array<WorldDrop, DropCapacity>;
    struct Checkpoint {
        unsigned rewards = 0;
        GroundItems drops{};
    };
    explicit Stage(bool campaign = false, StageId id = StageId::Ruins, Loadout carried = {}, Growth growth = {});
    Stage(StageId id, Loadout carried, Growth growth, const Checkpoint& checkpoint, bool cleared);
    static constexpr double Step = 1.0 / 120.0;
    static constexpr auto Surfaces = Definition(StageId::Ruins).surfaces;

    void Advance(double elapsed, PlayerInput input);

    const Player& GetPlayer() const noexcept { return player_; }
    const std::array<Monster, 2>& Monsters() const noexcept { return monsters_; }
    void SetFloraPractice(bool enabled) noexcept
    {
        if (floraPractice_ == enabled) return;
        floraPractice_ = enabled;
        practiceCleared_ = false;
        if (region_ == Region::Training)
            monsters_[0] = Monster(Layout().enemies[0].kind,
                enabled ? Layout().startX + 9.0f : Layout().enemies[0].x);
    }
    void RestartPractice(bool floraMode)
    {
        *this = Stage{};
        SetFloraPractice(floraMode);
    }
    bool MonsterActive(std::size_t index) const noexcept
    { return index < monsters_.size() && (region_ != Region::Training || !floraPractice_ || index == 0); }
    unsigned Kills() const noexcept { return kills_; }
    Region Area() const noexcept { return region_; }
    const Boss& GetBoss() const noexcept { return boss_; }
    unsigned ElapsedTicks() const noexcept { return ticks_; }
    unsigned PoseTicks() const noexcept { return poseTicks_; }
    unsigned LandingTicks() const noexcept { return landingTicks_; }
    bool PracticeBurstTail() const noexcept { return practiceBurstTail_; }
    bool PracticeCleared() const noexcept { return practiceCleared_; }
    const std::array<VisualEvent, 8>& VisualEvents() const noexcept { return visualEvents_; }
    void DiscardInput() noexcept { pending_ = {}; }
    void DiscardSkillVisuals() noexcept
    {
        for (auto& event : visualEvents_)
            if (event.kind == VisualEventKind::SkillK || event.kind == VisualEventKind::SkillL)
                event.used = false;
    }
    float CameraX() const noexcept { return cameraX_; }
    float CameraY() const noexcept { return cameraY_; }
    const StageDefinition& Layout() const noexcept { return Definition(id_); }
    const Loadout& Items() const noexcept { return items_; }
    const GroundItems& Drops() const noexcept { return checkpoint_.drops; }
    const Checkpoint& SavedState() const noexcept { return checkpoint_; }
    ItemNotice Notice() const noexcept;
    void PickUp();
    void ActivateInventorySlot(std::size_t slot);
    void DiscardInventorySlot(std::size_t slot);
    UpgradeResult Upgrade(Skill skill) noexcept
    {
        return player_.Hp().Alive() ? player_.Upgrade(skill) : UpgradeResult::None;
    }
    bool RecentLevelUp() const noexcept { return levelUp_ && ticks_ - levelUpTick_ < 240; }

private:
    void CompleteFloraPractice() noexcept;
    void UpdateCombat(float dt);
    void UpdateBoss(float dt);
    void FollowPlayer();
    void DamagePlayer(int damage);
    void AwardExperience(int amount) noexcept;
    bool ClaimReward(std::size_t index) noexcept;
    void RecordVisual(VisualEventKind kind, float x, float y, int damage = 0, int facing = 1) noexcept;
    bool SpawnDrop(ItemStack item, float x, float y, bool bossReward = false);
    void DropReward(EnemyKind kind, float x);
    void DropBossReward();
    void SetNotice(ItemResult result, ItemStack item = {}) noexcept { notice_ = {result, item, ticks_}; }

    StageId id_;
    Loadout items_;
    Checkpoint checkpoint_{};
    ItemNotice notice_;
    Player player_;
    std::array<Monster, 2> monsters_;
    unsigned kills_ = 0;
    Region region_;
    Boss boss_;
    unsigned ticks_ = 0;
    unsigned poseTicks_ = 0;
    unsigned landingTicks_ = 0;
    bool practiceBurstTail_ = false;
    bool floraPractice_ = false;
    bool practiceCleared_ = false;
    bool levelUp_ = false;
    unsigned levelUpTick_ = 0;
    std::array<VisualEvent, 8> visualEvents_{};
    std::size_t nextVisual_ = 0;
    double remaining_ = 0.0;
    PlayerInput pending_;
    float cameraX_;
    float cameraY_ = 2.1f;
};
