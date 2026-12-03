#include "Combat.h"

#include <algorithm>
#include <cmath>

bool Box::Intersects(const Box& other) const noexcept
{
    return left < other.right && right > other.left && bottom < other.top && top > other.bottom;
}

const MoveData& Describe(Move move)
{
    static constexpr std::array<MoveData, 6> moves{{
        {0, 0, 0, 0, 0, 0},
        {8, 10, 32, 12, 1.55f, 1.55f},
        {9, 10, 35, 16, 1.75f, 1.65f},
        {13, 12, 44, 24, 2.05f, 1.85f},
        {12, 14, 46, 30, 3.1f, 1.9f},
        {17, 12, 49, 38, 2.25f, 2.3f},
    }};
    return moves[static_cast<std::size_t>(move)];
}

void Attack::Start(Move move) noexcept
{
    Start(move, Describe(move));
}

void Attack::Start(Move move, MoveData data) noexcept
{
    move_ = move;
    data_ = data;
    age_ = 0;
    hits_ = 0;
}

void Attack::Tick() noexcept
{
    if (move_ != Move::None && ++age_ >= data_.total) {
        Start(Move::None);
    }
}

bool Attack::Active() const
{
    const auto& data = data_;
    return age_ >= data.startup && age_ < data.startup + data.active;
}

bool Attack::ComboWindow() const
{
    return move_ == Move::Slash1 || move_ == Move::Slash2;
}

Box Attack::Hitbox(float x, float y, int facing) const
{
    const auto& data = data_;
    if (move_ == Move::Burst) {
        return {x - data.reach, y, x + data.reach, y + data.height};
    }
    return facing > 0 ? Box{x, y + 0.12f, x + data.reach, y + data.height}
        : Box{x - data.reach, y + 0.12f, x, y + data.height};
}

bool Attack::Claim(std::size_t target) noexcept
{
    if (target >= 32) {
        return false;
    }
    const auto bit = std::uint32_t{1} << target;
    if ((hits_ & bit) != 0) {
        return false;
    }
    hits_ |= bit;
    return true;
}

bool Health::Damage(int amount) noexcept
{
    if (!Alive() || amount <= 0) {
        return false;
    }
    value_ -= (std::min)(amount, value_);
    return true;
}

bool Health::Heal(int amount) noexcept
{
    if (!Alive() || value_ == maximum_ || amount <= 0) return false;
    value_ += (std::min)(amount, maximum_ - value_);
    return true;
}

void Health::SetMaximum(int maximum) noexcept
{
    maximum_ = (std::max)(1, maximum);
    value_ = (std::min)(value_, maximum_);
}

namespace {
struct EnemyProfile {
    int hp, windup, active, recovery, damage, hitStun;
    float notice, range, follow, speed, targetHeight, reach, bottom, top, lunge;
    float shotSpeed, shotHeight, shotWidth, shotHalfHeight;
    int shotLife;
};

constexpr EnemyProfile profiles[]{
    {52, 33, 12, 46, 18, 26, 5.25f, 1.28f, 0.85f, 2.25f, 1.20f, 1.35f, 0.10f, 1.30f, 0, 0, 0, 0, 0, 0},
    {44, 39,  0, 85, 14, 26, 9.00f, 6.25f, 4.50f, 1.55f, 1.20f, 0, 0, 0, 0, 8.0f, 0.82f, 0.16f, 0.16f, 145},
    {46, 25, 18, 62, 15, 29, 6.10f, 2.22f, 1.90f, 3.10f, 1.04f, 0.98f, 0.07f, 0.98f, 10.8f, 0, 0, 0, 0, 0},
    {48, 54,  0, 84, 17, 28, 9.50f, 6.40f, 4.80f, 1.35f, 2.25f, 0, 0, 0, 0, 6.0f, 1.24f, 0.22f, 0.25f, 178},
    {72, 49, 18, 64, 24, 22, 5.85f, 1.66f, 1.25f, 1.62f, 1.75f, 1.85f, 0.45f, 1.80f, 0, 0, 0, 0, 0, 0},
    {56, 31,  0, 76, 13, 25, 9.75f, 7.20f, 5.35f, 1.80f, 1.05f, 0, 0, 0, 0, 12.0f, 0.51f, 0.29f, 0.09f, 115},
};

const EnemyProfile& Profile(EnemyKind kind) { return profiles[static_cast<std::size_t>(kind)]; }
}

Monster::Monster(EnemyKind kind, float spawn)
    : kind_(kind), spawn_(spawn), x_(spawn), health_(Profile(kind).hp)
{
}

bool Monster::Ranged() const noexcept { return Profile(kind_).shotLife > 0; }

unsigned Monster::StateDuration() const noexcept
{
    const auto& profile = Profile(kind_);
    switch (state_) {
    case EnemyState::Windup: return profile.windup;
    case EnemyState::Strike: return profile.active;
    case EnemyState::Recover: return profile.recovery;
    case EnemyState::Hit: return profile.hitStun;
    default: return 0;
    }
}

void Monster::Update(float dt, float playerX, float playerY, bool playerAlive, float left, float right, bool respawn)
{
    if (stateAge_ < 0xffffffffu) ++stateAge_;
    moved_ = false;
    if (state_ == EnemyState::Dead && !respawn) return;
    const auto& profile = Profile(kind_);
    if (state_ == EnemyState::Strike && timer_ > 1 && profile.lunge > 0) {
        x_ = std::clamp(x_ + facing_ * profile.lunge * dt, left + 0.48f, right - 0.48f);
    }
    if (timer_ > 0 && --timer_ > 0) {
        return;
    }

    switch (state_) {
    case EnemyState::Dead:
        health_.Restore();
        x_ = spawn_;
        facing_ = -1;
        Enter(EnemyState::Idle);
        return;
    case EnemyState::Windup:
        if (Ranged()) {
            shot_ = {true, x_ + facing_ * 0.59f, profile.shotHeight, facing_, profile.shotLife,
                profile.shotWidth, profile.shotHalfHeight};
            Enter(EnemyState::Recover);
            timer_ = profile.recovery;
        } else {
            Enter(EnemyState::Strike);
            timer_ = profile.active;
            contactSpent_ = false;
        }
        return;
    case EnemyState::Strike:
        Enter(EnemyState::Recover);
        timer_ = profile.recovery;
        return;
    default:
        break;
    }

    const float delta = playerX - x_;
    const float distance = std::abs(delta);
    if (!playerAlive || distance > profile.notice) {
        Enter(EnemyState::Idle);
        return;
    }
    if (delta != 0) {
        facing_ = delta > 0 ? 1 : -1;
    }
    if (distance <= profile.range && playerY < profile.targetHeight && !shot_.active) {
        Enter(EnemyState::Windup);
        timer_ = profile.windup;
        return;
    }
    Enter(EnemyState::Chase);
    if (distance > profile.follow) {
        const float next = std::clamp(x_ + facing_ * profile.speed * dt, left + 0.48f, right - 0.48f);
        moved_ = next != x_;
        x_ = next;
    }
}

bool Monster::TakeHit(int damage)
{
    if (!health_.Damage(damage)) {
        return false;
    }
    Enter(health_.Alive() ? EnemyState::Hit : EnemyState::Dead);
    stateAge_ = 0;
    moved_ = false;
    timer_ = health_.Alive() ? Profile(kind_).hitStun : 480;
    return true;
}

int Monster::ContactDamage(const Box& player)
{
    if (state_ != EnemyState::Strike || contactSpent_) {
        return 0;
    }
    const auto& profile = Profile(kind_);
    const Box contact = facing_ > 0 ? Box{x_, profile.bottom, x_ + profile.reach, profile.top}
        : Box{x_ - profile.reach, profile.bottom, x_, profile.top};
    if (!contact.Intersects(player)) {
        return 0;
    }
    contactSpent_ = true;
    return profile.damage;
}

int Monster::ProjectileDamage(float dt, const Box& player, bool playerAlive, float left, float right)
{
    if (!shot_.active) {
        return 0;
    }
    shot_.x += shot_.direction * Profile(kind_).shotSpeed * dt;
    if (--shot_.life == 0 || shot_.x < left || shot_.x > right) {
        shot_.active = false;
    } else if (playerAlive && shot_.Hitbox().Intersects(player)) {
        shot_.active = false;
        return Profile(kind_).damage;
    }
    return 0;
}

