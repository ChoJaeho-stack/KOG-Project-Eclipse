#pragma once

#include "Stage.h"
#include <limits>

enum class Screen { Menu, Playing, Paused, GameOver, Clear, StageClear };

struct CampaignState {
    std::size_t stage = 0;
    unsigned cleared = 0;
    bool atClear = false;
    unsigned ticks = 0;
    Loadout items;
    Growth growth;
    std::array<Stage::Checkpoint, stageDefinitions.size()> checkpoints{};

    bool Cleared(std::size_t index) const noexcept
    {
        return index < checkpoints.size() && (cleared & (1u << index)) != 0;
    }
    bool Unlocked(std::size_t index) const noexcept
    {
        return index < checkpoints.size() && (index == 0 || Cleared(index - 1));
    }
    bool ValidProgress() const noexcept
    {
        if (cleared >= (1u << checkpoints.size()) || (cleared & (cleared + 1)) != 0 ||
            !Unlocked(stage) || (atClear && !Cleared(stage))) return false;
        for (std::size_t i = 0; i < checkpoints.size(); ++i) {
            const unsigned rewards = checkpoints[i].rewards;
            if (rewards > Stage::AllRewards || (!Unlocked(i) && rewards != 0) ||
                ((rewards & 0b100) != 0) != Cleared(i) ||
                (Cleared(i) && rewards != Stage::AllRewards)) return false;
        }
        return true;
    }
};

class Campaign {
public:
    void Start()
    {
        Restore({});
    }
    bool Next()
    {
        return screen_ == Screen::StageClear && Select(Number());
    }
    void Retry() { Select(Number() - 1); }
    bool Select(std::size_t index)
    {
        if (!state_.Unlocked(index)) return false;
        auto next = Snapshot();
        next.stage = index;
        next.atClear = false;
        return Restore(next);
    }
    CampaignState Snapshot() const
    {
        auto result = state_;
        result.ticks = TotalTicks();
        result.atClear = stage_.Area() == Region::Cleared;
        result.items = stage_.Items();
        result.growth = stage_.GetPlayer().Progress();
        result.checkpoints[result.stage] = stage_.SavedState();
        return result;
    }
    bool Restore(const CampaignState& state)
    {
        if (!state.ValidProgress()) return false;
        state_ = state;
        stage_ = Stage{stageDefinitions[state.stage].id, state.items, state.growth,
            state.checkpoints[state.stage], state.atClear};
        screen_ = state.atClear ? CompletionScreen() : Screen::Playing;
        return true;
    }
    void Menu() noexcept { screen_ = Screen::Menu; }
    void TogglePause() noexcept
    {
        if (screen_ == Screen::Playing) {
            stage_.DiscardInput();
            screen_ = Screen::Paused;
        } else if (screen_ == Screen::Paused) {
            screen_ = Screen::Playing;
        }
    }
    bool Advance(double elapsed, PlayerInput input)
    {
        if (screen_ != Screen::Playing) return false;
        stage_.Advance(elapsed, input);
        if (!stage_.GetPlayer().Hp().Alive()) screen_ = Screen::GameOver;
        if (stage_.Area() == Region::Cleared) {
            state_.cleared |= 1u << state_.stage;
            screen_ = CompletionScreen();
            return true;
        }
        return false;
    }

    Screen Current() const noexcept { return screen_; }
    const Stage& World() const noexcept { return stage_; }
    bool CanManageItems() const noexcept
    {
        return screen_ == Screen::Playing || screen_ == Screen::Paused || screen_ == Screen::StageClear ||
            screen_ == Screen::Clear;
    }
    void PickUp() { if (CanManageItems()) stage_.PickUp(); }
    void DiscardInput() noexcept { stage_.DiscardInput(); }
    void ActivateInventorySlot(std::size_t slot) { if (CanManageItems()) stage_.ActivateInventorySlot(slot); }
    void DiscardInventorySlot(std::size_t slot) { if (CanManageItems()) stage_.DiscardInventorySlot(slot); }
    UpgradeResult Upgrade(Skill skill) noexcept
    {
        return CanManageItems() ? stage_.Upgrade(skill) : UpgradeResult::None;
    }
    std::size_t Number() const noexcept { return state_.stage + 1; }
    unsigned TotalKills() const noexcept
    {
        unsigned total = 0;
        for (std::size_t i = 0; i < state_.checkpoints.size(); ++i) {
            const unsigned rewards = i == state_.stage ? stage_.SavedState().rewards : state_.checkpoints[i].rewards;
            for (unsigned bit : {1u, 2u, 4u}) total += (rewards & bit) != 0;
        }
        return total;
    }
    unsigned TotalTicks() const noexcept
    {
        const auto room = (std::numeric_limits<unsigned>::max)() - state_.ticks;
        return state_.ticks + (std::min)(stage_.ElapsedTicks(), room);
    }

private:
    Screen CompletionScreen() const noexcept { return Number() == stageDefinitions.size() ? Screen::Clear : Screen::StageClear; }
    Stage stage_{true};
    Screen screen_ = Screen::Menu;
    CampaignState state_;
};
