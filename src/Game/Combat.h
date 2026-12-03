#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

struct Box {
    float left, bottom, right, top;
    bool Intersects(const Box& other) const noexcept;
};

enum class Move { None, Slash1, Slash2, Slash3, Sweep, Burst };

struct MoveData {
    int startup, active, total, damage;
    float reach, height;
};

const MoveData& Describe(Move move);

class Attack {
public:
    void Start(Move move) noexcept;
    void Start(Move move, MoveData data) noexcept;
    void Tick() noexcept;
    bool Active() const;
    bool ComboWindow() const;
    Box Hitbox(float x, float y, int facing) const;
    bool Claim(std::size_t target) noexcept;
    Move Current() const noexcept { return move_; }
    int Age() const noexcept { return age_; }
    const MoveData& Data() const noexcept { return data_; }

private:
    Move move_ = Move::None;
    MoveData data_{};
    int age_ = 0;
    std::uint32_t hits_ = 0;
};

class Health {
public:
    explicit Health(int maximum) : value_(maximum), maximum_(maximum) {}
    bool Damage(int amount) noexcept;
    bool Heal(int amount) noexcept;
    void SetMaximum(int maximum) noexcept;
    void Restore() noexcept { value_ = maximum_; }
    int Value() const noexcept { return value_; }
    int Maximum() const noexcept { return maximum_; }
    bool Alive() const noexcept { return value_ > 0; }

private:
    int value_;
    int maximum_;
};

enum class EnemyKind { Melee, Ranged, Stalker, Hexer, Sentinel, Arbalist };
enum class EnemyState { Idle, Chase, Windup, Strike, Recover, Hit, Dead };

struct Projectile {
    bool active = false;
    float x = 0, y = 0;
    int direction = 1;
    int life = 0;
    float halfWidth = 0.16f;
    float halfHeight = 0.16f;

    Box Hitbox() const noexcept { return {x - halfWidth, y - halfHeight, x + halfWidth, y + halfHeight}; }
};

class Monster {
public:
    Monster(EnemyKind kind, float spawn);
    void Update(float dt, float playerX, float playerY, bool playerAlive, float left, float right, bool respawn = true);
    bool TakeHit(int damage);
    int ContactDamage(const Box& player);
    int ProjectileDamage(float dt, const Box& player, bool playerAlive, float left, float right);
    void DiscardShot() noexcept { shot_.active = false; }

    float X() const noexcept { return x_; }
    int Facing() const noexcept { return facing_; }
    EnemyKind Kind() const noexcept { return kind_; }
    bool Ranged() const noexcept;
    EnemyState State() const noexcept { return state_; }
    unsigned StateAge() const noexcept { return stateAge_; }
    unsigned StateDuration() const noexcept;
    bool Moving() const noexcept { return moved_; }
    const Health& Hp() const noexcept { return health_; }
    const Projectile& Shot() const noexcept { return shot_; }
    Box Hurtbox() const noexcept { return {x_ - 0.48f, 0, x_ + 0.48f, 1.35f}; }

private:
    void Enter(EnemyState state) noexcept
    {
        if (state_ != state) { state_ = state; stateAge_ = 0; }
    }
    unsigned stateAge_ = 0;
    bool moved_ = false;
    EnemyKind kind_;
    float spawn_;
    float x_;
    Health health_;
    EnemyState state_ = EnemyState::Idle;
    int facing_ = -1;
    int timer_ = 0;
    bool contactSpent_ = false;
    Projectile shot_;
};

