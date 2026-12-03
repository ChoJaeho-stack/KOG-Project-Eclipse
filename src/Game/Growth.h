#pragma once

#include "Combat.h"
#include "Item.h"

enum class Skill { Combo, Sweep, Burst };
enum class UpgradeResult { None, Applied, MaxRank, NoPoints };

class Growth {
public:
    static constexpr int MaxLevel = 20;
    static constexpr int MaxRank = 5;
    bool Restore(int level, int xp, int points, const std::array<int, 3>& ranks) noexcept
    {
        if (level < 1 || level > MaxLevel || xp < 0 || points < 0 || points >= level) return false;
        Growth candidate;
        candidate.level_ = level;
        if (level == MaxLevel ? xp != 0 : xp >= candidate.Needed()) return false;
        int spent = 0;
        for (const int rank : ranks) {
            if (rank < 0 || rank > MaxRank) return false;
            spent += rank;
        }
        if (spent + points != level - 1) return false;
        candidate.experience_ = xp;
        candidate.points_ = points;
        candidate.ranks_ = ranks;
        *this = candidate;
        return true;
    }

    int Level() const noexcept { return level_; }
    int Experience() const noexcept { return experience_; }
    int Needed() const noexcept { return level_ == MaxLevel ? 0 : 40 + 35 * (level_ - 1); }
    int Points() const noexcept { return points_; }
    int Rank(Skill skill) const noexcept { return ranks_[static_cast<std::size_t>(skill)]; }
    Stats Bonuses() const noexcept
    {
        const int levels = level_ - 1;
        const int veteranLevels = level_ > 10 ? level_ - 10 : 0;
        return {2 * levels, levels, 6 * levels + 2 * veteranLevels};
    }

    bool Award(int amount) noexcept
    {
        if (amount <= 0 || level_ == MaxLevel) return false;
        const int before = level_;
        while (level_ < MaxLevel && amount >= Needed() - experience_) {
            amount -= Needed() - experience_;
            experience_ = 0;
            ++level_;
            ++points_;
        }
        if (level_ < MaxLevel) experience_ += amount;
        return level_ != before;
    }

    UpgradeResult Upgrade(Skill skill) noexcept
    {
        if (Rank(skill) == MaxRank) return UpgradeResult::MaxRank;
        if (points_ == 0) return UpgradeResult::NoPoints;
        ++ranks_[static_cast<std::size_t>(skill)];
        --points_;
        return UpgradeResult::Applied;
    }

private:
    int level_ = 1;
    int experience_ = 0;
    int points_ = 0;
    std::array<int, 3> ranks_{};
};

constexpr Skill SkillFor(Move move) noexcept
{
    return move == Move::Sweep ? Skill::Sweep : move == Move::Burst ? Skill::Burst : Skill::Combo;
}

inline MoveData SkillMove(Move move, int rank)
{
    auto data = Describe(move);
    if (move == Move::None) return data;
    constexpr int damagePerRank[]{2, 4, 6};
    constexpr float reachPerRank[]{0.08f, 0.18f, 0.12f};
    const auto index = static_cast<std::size_t>(SkillFor(move));
    data.damage += rank * damagePerRank[index];
    data.reach += rank * reachPerRank[index];
    const int advancedRanks = rank > 2 ? rank - 2 : 0;
    if (SkillFor(move) == Skill::Combo) {
        data.total -= rank;
        data.damage += advancedRanks;
    }
    if (move == Move::Sweep) data.reach += 0.04f * advancedRanks;
    return data;
}

constexpr int SkillCooldown(Skill skill, int rank) noexcept
{
    if (skill == Skill::Sweep) return 360 - 18 * rank;
    if (skill == Skill::Burst) return 120;
    return 0;
}
