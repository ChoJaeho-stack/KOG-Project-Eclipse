#pragma once

#include "TitleMenu.h"
#include <cwchar>
#include <string_view>

inline constexpr wchar_t CampaignIntroduction[] = L"세 지역을 되찾는 기사 이야기   ·   3/F3 안내";
inline constexpr wchar_t CampaignGuide[] =
    L"모험 안내   1 / 2\n"
    L"필드의 적 둘을 처치하고 오른쪽 문을 지나 보스에 도전하세요.\n"
    L"A/D 또는 ←/→ 이동   Space 점프   Shift 회피\n"
    L"J 연속 베기   K 휩쓸기   L 파열   E 전리품 획득\n"
    L"←/→ 안내 전환   3/F3 닫기";
inline constexpr wchar_t CampaignGuideMenus[] =
    L"모험 안내   2 / 2\n"
    L"I 가방   U 성장   P 일시정지   S 저장 (정지·클리어)\n"
    L"R 재도전   M 타이틀   F8 상세 정보   ·   F2 연습장 P: L 강조 정지/재생\n"
    L"1/F1 큐브   2/F2 연습   4/F4 2D / HD / 3D   5/F9 그래픽 품질\n"
    L"←/→ 안내 전환   3/F3 닫기";
inline constexpr wchar_t EndingHeading[] = L"왕국에 돌아온 새벽";

inline void ItemLine(const Stage& stage, wchar_t (&text)[112])
{
    const auto& items = stage.Items();
    const auto notice = stage.Notice();
    const wchar_t* message = L"E 획득   I 가방   U 성장";
    wchar_t acquired[64]{};
    switch (notice.result) {
    case ItemResult::PickedUp:
        swprintf_s(acquired, L"+%u %ls", notice.item.quantity, Describe(notice.item.id).name);
        message = acquired;
        break;
    case ItemResult::BagFull: message = L"가방이 가득 찼습니다"; break;
    case ItemResult::GroundFull: message = L"바닥에 놓을 공간이 없습니다"; break;
    case ItemResult::NoNearby: message = L"주변에 전리품이 없습니다"; break;
    default: break;
    }
    swprintf_s(text, L"골드 %llu  물약 %u  |  %ls", static_cast<unsigned long long>(items.gold),
        items.inventory.Count(ItemId::Potion) + items.inventory.Count(ItemId::GreaterPotion), message);
}

inline void GrowthLine(const Stage& stage, wchar_t (&text)[70])
{
    const auto& growth = stage.GetPlayer().Progress();
    const wchar_t* notice = stage.RecentLevelUp() ? L"  레벨 상승!" : L"";
    if (growth.Needed() == 0) swprintf_s(text, L"레벨 %d  경험치 최대%ls", growth.Level(), notice);
    else swprintf_s(text, L"레벨 %d  경험치 %d/%d%ls", growth.Level(), growth.Experience(), growth.Needed(), notice);
}

inline std::wstring_view StageClearOverlay(const Campaign& campaign, const wchar_t* notice, wchar_t (&text)[400])
{
    const auto number = campaign.Number();
    if (campaign.Current() != Screen::StageClear || number >= stageDefinitions.size()) return {};
    wchar_t items[112]{}, growth[70]{};
    ItemLine(campaign.World(), items);
    GrowthLine(campaign.World(), growth);
    swprintf_s(text, L"스테이지 %zu 클리어\n다음 지역   %ls\n%ls  |  처치 %u   %ls\n%ls\n"
        L"Enter 다음 지역   S 저장   R 재도전   M 타이틀",
        number, stageDefinitions[number].name, growth, campaign.TotalKills(), notice, items);
    return text;
}

inline std::wstring_view EndingOverlay(const Campaign& campaign, const wchar_t* notice, wchar_t (&text)[400])
{
    const auto seconds = campaign.TotalTicks() / 120;
    const auto level = campaign.World().GetPlayer().Progress().Level();
    swprintf_s(text, L"%ls\n철의 섭정이 쓰러지고 세 지역에 평화가 돌아왔습니다.\n"
        L"최종 클리어   %02u:%02u   누적 처치 %u   레벨 %d\n"
        L"%ls\nEnter / M 타이틀   R 재도전   S 저장",
        EndingHeading, seconds / 60, seconds % 60, campaign.TotalKills(), level,
        *notice ? notice : L"E 전리품 획득   I 가방   U 성장");
    return text;
}

inline bool ReturnToCampaignTitle(Screen screen, bool title, bool enter) noexcept
{
    return title || (enter && screen == Screen::Clear);
}


inline const wchar_t* SaveDescription(SaveResult result) noexcept
{
    switch (result) {
    case SaveResult::Ok: return L"저장 있음";
    case SaveResult::Missing: return L"저장 없음";
    case SaveResult::Corrupt: return L"저장 손상";
    default: return L"저장 접근 불가";
    }
}

inline std::wstring_view TitleOverlay(const TitleMenu& title, SaveResult save, const CampaignState& saved,
    const wchar_t* notice, wchar_t (&text)[400], bool floraUnavailable = false)
{
    const auto marker = [](bool selected) { return selected ? L">" : L" "; };
    switch (title.Page()) {
    case TitlePage::ConfirmNew:
        swprintf_s(text, L"기존 저장을 초기화할까요?\n새 게임을 시작하면 이전 진행이 지워집니다.\n"
            L"Y 확인     Backspace 취소\n%ls", *notice ? notice : SaveDescription(save));
        break;
    case TitlePage::Stages: {
        wchar_t rows[3][88]{};
        for (std::size_t i = 0; i < stageDefinitions.size(); ++i) {
            const wchar_t* status = saved.Cleared(i) ? L"완료" : saved.Unlocked(i) ? L"해금" : L"잠김";
            swprintf_s(rows[i], L"%ls  %zu. %ls   [%ls]", marker(title.SelectedStage() == i),
                i + 1, stageDefinitions[i].name, status);
        }
        const bool available = save == SaveResult::Ok || save == SaveResult::Missing;
        swprintf_s(text, L"스테이지 선택\n%ls\n%ls\n%ls\n%ls", rows[0], rows[1], rows[2],
            available ? L"↑/↓ 선택     Enter 시작     Backspace 뒤로" : SaveDescription(save));
        break;
    }
    case TitlePage::Characters:
        swprintf_s(text, L"캐릭터 선택\n%ls  수호 기사\n%ls  플로라  Flora\n%ls\n%ls",
            marker(!title.PreviewFlora()), marker(title.PreviewFlora()),
            floraUnavailable ? L"플로라 에셋을 불러올 수 없습니다" : L"↑/↓ 또는 ←/→ 선택  ·  Enter 확인",
            L"Backspace 취소");
        break;
    case TitlePage::Main:
        swprintf_s(text, L"PROJECT ECLIPSE\n%ls  새 게임   ·   C 캐릭터 선택\n%ls  이어하기  [%ls]\n%ls  스테이지 선택\n"
            L"%ls  종료   ·   %ls",
            marker(title.Selection() == 0), marker(title.Selection() == 1), SaveDescription(save),
            marker(title.Selection() == 2), marker(title.Selection() == 3), CampaignIntroduction);
        break;
    }
    return text;
}
