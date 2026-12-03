#pragma once

#include "Combat.h"

enum class BossState { Waiting, Pursuit, Tell, Active, Recovery, Transition, Dead };
enum class Pattern { Smash, Charge, Shot, Area, Thorns, Volley, Cleave, Shockwave };
enum class BossKind { Warden, Matriarch, Regent };

class Boss {
public:
    explicit Boss(BossKind kind = BossKind::Warden, float spawn = 31.5f, float gate = 23.5f, float wall = 38.0f);
    void Enter() noexcept;
    void Update(float dt, float playerX);
    bool TakeHit(int damage);
    void MarkDefeated() noexcept;
    int ContactDamage(const Box& player);
    int ProjectileDamage(float dt, const Box& player);

    Box Hurtbox() const noexcept { return {x_ - 0.78f, 0, x_ + 0.78f, 2.45f}; }
    Box Danger() const noexcept;
    const Health& Hp() const noexcept { return hp_; }
    const Projectile& Shot() const noexcept { return shots_.front(); }
    const std::array<Projectile, 2>& Shots() const noexcept { return shots_; }
    BossKind Kind() const noexcept { return kind_; }
    bool UsesProjectiles() const noexcept;
    BossState State() const noexcept { return state_; }
    Pattern AttackPattern() const noexcept { return pattern_; }
    int Phase() const noexcept { return phase_; }
    int TicksLeft() const noexcept { return timer_; }
    unsigned StateAge() const noexcept { return age_; }
    unsigned HitAge() const noexcept { return hitAge_; }
    int VisualFacing() const noexcept { return state_==BossState::Pursuit && x_!=previousX_ ? (x_<previousX_?-1:1) : facing_; }
    bool Moving() const noexcept { return x_!=previousX_; }
    float X() const noexcept { return x_; }

    static constexpr float Gate = 23.5f;
    static constexpr float Wall = 38.0f;

private:
    void SetState(BossState state) noexcept
    {
        if (state_!=state) { state_=state; age_=0; }
    }
    unsigned age_=0,hitAge_=24;
    void StartTell(float playerX);
    void StartAttack();

    BossKind kind_;
    Health hp_;
    BossState state_ = BossState::Waiting;
    Pattern pattern_ = Pattern::Smash;
    std::array<Projectile, 2> shots_{};
    float x_, previousX_, gate_, wall_, targetX_ = 0;
    int phase_ = 1;
    int order_ = 0;
    int timer_ = 0;
    int facing_ = -1;
    int projectileDamage_ = 0;
    bool spent_ = false;
};

