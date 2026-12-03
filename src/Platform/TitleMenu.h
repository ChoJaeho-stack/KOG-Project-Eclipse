#pragma once

#include "../Game/CampaignSave.h"

enum class TitlePage { Main, Stages, ConfirmNew, Characters };
enum class TitleAction { None, NewGame, ReplaceSave, Continue, SelectStage, Exit, ChooseKnight, ChooseFlora };

class TitleMenu {
public:
    TitlePage Page() const noexcept { return page_; }
    int Selection() const noexcept { return selected_; }
    void OpenCharacters(bool flora) noexcept { page_ = TitlePage::Characters; avatar_ = flora ? 1 : 0; }
    void CloseCharacters() noexcept { page_ = TitlePage::Main; }
    bool PreviewFlora() const noexcept { return avatar_ == 1; }
    void PointAt(int item) noexcept
    {
        if (page_ == TitlePage::Stages && item >= 0 && item < 3) stage_=item;
        if (page_ == TitlePage::Main && item >= 0 && item < 4) selected_=item;
        if (page_ == TitlePage::Characters && item >= 0 && item < 2) avatar_=item;
    }
    std::size_t SelectedStage() const noexcept { return static_cast<std::size_t>(stage_); }

    TitleAction Update(int vertical, bool enter, bool back, bool confirm, SaveResult save,
        const CampaignState& state) noexcept
    {
        if (back) {
            page_ = TitlePage::Main;
            return TitleAction::None;
        }
        if (page_ == TitlePage::Characters) {
            avatar_ = std::clamp(avatar_ + vertical, 0, 1);
            return enter ? (avatar_ == 1 ? TitleAction::ChooseFlora : TitleAction::ChooseKnight) : TitleAction::None;
        }
        if (page_ == TitlePage::ConfirmNew) return confirm ? TitleAction::ReplaceSave : TitleAction::None;
        if (page_ == TitlePage::Stages) {
            stage_ = std::clamp(stage_ + vertical, 0, static_cast<int>(stageDefinitions.size() - 1));
            return enter && (save == SaveResult::Missing || save == SaveResult::Ok) && state.Unlocked(SelectedStage())
                ? TitleAction::SelectStage : TitleAction::None;
        }
        selected_ = std::clamp(selected_ + vertical, 0, 3);
        if (!enter) return TitleAction::None;
        switch (selected_) {
        case 0:
            if (save == SaveResult::Missing) return TitleAction::NewGame;
            page_ = TitlePage::ConfirmNew;
            break;
        case 1: if (save == SaveResult::Ok) return TitleAction::Continue; break;
        case 2: page_ = TitlePage::Stages; break;
        case 3: return TitleAction::Exit;
        }
        return TitleAction::None;
    }

private:
    TitlePage page_ = TitlePage::Main;
    int selected_ = 0;
    int stage_ = 0;
    int avatar_ = 0;
};
