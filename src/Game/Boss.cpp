#include "Boss.h"

#include <algorithm>
#include <cmath>

namespace {
struct BossProfile {
    int hp, second, third, recovery, recoveryScale, tellScale, transition;
    float pursue, charge, projectile;
    Pattern orders[3][4];
};
constexpr BossProfile profiles[]{
    {144, 96, 48, 92, 14, 10, 58, 2.0f, 10.5f, 8.0f, {
        {Pattern::Smash, Pattern::Shot, Pattern::Charge, Pattern::Area},
        {Pattern::Charge, Pattern::Area, Pattern::Smash, Pattern::Shot},
        {Pattern::Area, Pattern::Charge, Pattern::Shot, Pattern::Smash}}},
    {168, 112, 56, 100, 14, 9, 64, 2.25f, 10.1f, 7.2f, {
        {Pattern::Thorns, Pattern::Smash, Pattern::Volley, Pattern::Charge},
        {Pattern::Volley, Pattern::Thorns, Pattern::Charge, Pattern::Smash},
        {Pattern::Thorns, Pattern::Charge, Pattern::Volley, Pattern::Smash}}},
    {198, 132, 66, 99, 15, 9, 62, 2.30f, 11.7f, 8.8f, {
        {Pattern::Cleave, Pattern::Shockwave, Pattern::Smash, Pattern::Charge},
        {Pattern::Shockwave, Pattern::Charge, Pattern::Cleave, Pattern::Smash},
        {Pattern::Charge, Pattern::Cleave, Pattern::Shockwave, Pattern::Smash}}},
};
const BossProfile& Profile(BossKind kind) { return profiles[static_cast<std::size_t>(kind)]; }
constexpr int tells[]{68, 75, 61, 86, 82, 70, 77, 73};
constexpr int damage[]{13, 16, 11, 15, 16, 12, 20, 17};
constexpr int chargeTicks = 37;
}

Boss::Boss(BossKind kind, float spawn, float gate, float wall)
    : kind_(kind), hp_(Profile(kind).hp), x_(spawn), previousX_(spawn), gate_(gate), wall_(wall)
{
}

bool Boss::UsesProjectiles() const noexcept
{
    return pattern_ == Pattern::Shot || pattern_ == Pattern::Volley || pattern_ == Pattern::Shockwave;
}

void Boss::Enter() noexcept
{
    SetState(BossState::Pursuit);
}

void Boss::StartTell(float playerX)
{
    facing_ = playerX < x_ ? -1 : 1;
    targetX_ = playerX;
    SetState(BossState::Tell);
    const int openingGrace = kind_ == BossKind::Warden && phase_ == 1 ? 10 : 0;
    timer_ = tells[static_cast<int>(pattern_)] - (phase_ - 1) * Profile(kind_).tellScale + openingGrace;
}

void Boss::StartAttack()
{
    SetState(BossState::Active);
    spent_ = false;
    previousX_ = x_;
    if (UsesProjectiles()) {
        const float start = x_ + facing_ * 0.90f;
        projectileDamage_ = damage[static_cast<int>(pattern_)];
        shots_ = {};
        if (pattern_ == Pattern::Volley) {
            shots_[0] = {true, start, 0.52f, facing_, 200, 0.18f, 0.15f};
            shots_[1] = {true, x_, 1.80f, facing_, 200, 0.25f, 0.19f};
        } else if (pattern_ == Pattern::Shockwave) {
            shots_[0] = {true, start, 0.23f, facing_, 200, 0.55f, 0.23f};
        } else {
            shots_[0] = {true, start, 0.74f, facing_, 200};
        }
        timer_ = 12;
    } else {
        timer_ = pattern_ == Pattern::Charge ? chargeTicks + 1 : 16;
    }
}

void Boss::Update(float dt, float playerX)
{
    if (age_<100000u) ++age_;
    if (hitAge_<24) ++hitAge_;
    previousX_ = x_;
    if (state_ == BossState::Active && pattern_ == Pattern::Charge && timer_ > 1) {
        x_ = std::clamp(x_ + facing_ * (Profile(kind_).charge + (phase_ - 1) * 2.0f) * dt,
            gate_ + 0.8f, wall_ - 0.8f);
    }
    if (timer_ > 0 && --timer_ > 0) return;

    switch (state_) {
    case BossState::Pursuit: {
        pattern_ = Profile(kind_).orders[phase_ - 1][order_];
        const float distance = playerX - x_;
        const float meleeRange = pattern_ == Pattern::Smash ? 1.75f : pattern_ == Pattern::Cleave ? 2.4f : 0;
        if (meleeRange > 0 && std::abs(distance) > meleeRange) {
            x_ += (distance < 0 ? -1 : 1) * (Profile(kind_).pursue + phase_ * 0.35f) * dt;
        } else {
            StartTell(playerX);
        }
        break;
    }
    case BossState::Tell:
        StartAttack();
        break;
    case BossState::Active:
        SetState(BossState::Recovery);
        timer_ = Profile(kind_).recovery - (phase_ - 1) * Profile(kind_).recoveryScale;
        break;
    case BossState::Recovery:
        order_ = (order_ + 1) % 4;
        SetState(BossState::Pursuit);
        break;
    case BossState::Transition:
        SetState(BossState::Pursuit);
        break;
    default:
        break;
    }
}

bool Boss::TakeHit(int amount)
{
    if (state_ == BossState::Waiting || state_ == BossState::Transition) return false;
    const auto& profile = Profile(kind_);
    if (phase_ < 3) {
        const int threshold = phase_ == 1 ? profile.second : profile.third;
        amount = (std::min)(amount, hp_.Value() - threshold);
    }
    if (!hp_.Damage(amount)) return false;
    hitAge_=0;
    if (!hp_.Alive()) {
        MarkDefeated();
        return true;
    }
    const int next = hp_.Value() <= profile.third ? 3 : hp_.Value() <= profile.second ? 2 : 1;
    if (next != phase_) {
        phase_ = next;
        order_ = 0;
        timer_ = profile.transition;
        SetState(BossState::Transition);
        shots_ = {};
    }
    return true;
}

void Boss::MarkDefeated() noexcept
{
    hp_.Damage(hp_.Value());
    SetState(BossState::Dead);
    phase_ = 3;
    timer_ = 0;
    shots_ = {};
}

Box Boss::Danger() const noexcept
{
    switch (pattern_) {
    case Pattern::Smash:
        return facing_ > 0 ? Box{x_, 0, x_ + 2.2f, 1.65f} : Box{x_ - 2.2f, 0, x_, 1.65f};
    case Pattern::Charge: {
        if (state_ == BossState::Tell) {
            const float end = std::clamp(x_ + facing_ * (Profile(kind_).charge + (phase_ - 1) * 2.0f) * chargeTicks / 120.0f,
                gate_ + 0.8f, wall_ - 0.8f);
            return {(std::min)(x_, end) - 0.8f, 0, (std::max)(x_, end) + 0.8f, 1.45f};
        }
        return {(std::min)(x_, previousX_) - 0.8f, 0, (std::max)(x_, previousX_) + 0.8f, 1.45f};
    }
    case Pattern::Shot:
        return facing_ > 0 ? Box{x_, 0.58f, wall_, 0.90f} : Box{gate_, 0.58f, x_, 0.90f};
    case Pattern::Area:
        return {x_ - 4.0f, 0, x_ + 4.0f, 1.10f};
    case Pattern::Thorns:
        return {targetX_ - 1.45f, 0, targetX_ + 1.45f, 1.14f};
    case Pattern::Volley:
        return facing_ > 0 ? Box{x_, 0.37f, wall_, 1.99f} : Box{gate_, 0.37f, x_, 1.99f};
    case Pattern::Cleave:
        return facing_ > 0 ? Box{x_ - 0.18f, 0.38f, x_ + 2.95f, 2.27f}
            : Box{x_ - 2.95f, 0.38f, x_ + 0.18f, 2.27f};
    case Pattern::Shockwave:
        return facing_ > 0 ? Box{x_, 0, wall_, 0.46f} : Box{gate_, 0, x_, 0.46f};
    }
    return {};
}

int Boss::ContactDamage(const Box& player)
{
    if (state_ != BossState::Active || UsesProjectiles() || spent_ || !Danger().Intersects(player)) {
        return 0;
    }
    spent_ = true;
    return damage[static_cast<int>(pattern_)];
}

int Boss::ProjectileDamage(float dt, const Box& player)
{
    int result = 0;
    for (std::size_t i = 0; i < shots_.size(); ++i) {
        auto& shot = shots_[i];
        if (!shot.active) continue;
        shot.x += shot.direction * (Profile(kind_).projectile + (phase_ - 1) * 1.25f + i * 1.5f) * dt;
        if (--shot.life == 0 || shot.x < gate_ || shot.x > wall_) {
            shot.active = false;
        } else if (shot.Hitbox().Intersects(player)) {
            shot.active = false;
            result = projectileDamage_;
        }
    }
    return result;
}

