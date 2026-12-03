#include "../Render/RenderLayout.h"
#include <windows.h>
#include <shlobj.h>

#include "Keyboard.h"
#include "FrameStats.h"
#include "WorldPanel.h"
#include "TitleMenu.h"
#include "CampaignPresentation.h"
#include "../Game/Stage.h"
#include "../Game/Campaign.h"
#include "../Render/Renderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace {
constexpr wchar_t className[] = L"ProjectEclipseWindow";
constexpr wchar_t windowTitle[] = L"PROJECT ECLIPSE";

struct WindowState {
    WindowState() = default;
    WindowState(const WindowState&) = delete;
    WindowState& operator=(const WindowState&) = delete;
    ~WindowState()
    {
        if (handle) DestroyWindow(handle);
    }

    HWND handle = nullptr;
    Keyboard keyboard;
    std::optional<POINT> click;
    UINT width = 0;
    UINT height = 0;
    bool minimized = false;
};

enum class View { Campaign, Training, Cube };

constexpr const wchar_t* screens[]{L"타이틀", L"진행 중", L"일시정지", L"게임 오버", L"클리어", L"구역 클리어"};
constexpr const wchar_t* regions[]{L"연습", L"필드", L"통로", L"보스 구역", L"완료"};
constexpr const wchar_t* bossStates[]{L"대기", L"추적", L"공격 예고", L"공격 중", L"회복", L"페이즈 전환", L"쓰러짐"};
constexpr const wchar_t* patterns[]{L"강타", L"돌진", L"투사체", L"광역 강타",
    L"가시", L"연속 사격", L"횡베기", L"충격파"};
constexpr const wchar_t* playerStates[]{L"대기", L"달리기", L"점프", L"낙하", L"공격", L"회피", L"피격", L"쓰러짐"};
constexpr const wchar_t* enemyNames[]{L"폐허 약탈자", L"재의 술사", L"숲 추적자", L"덩굴 마녀", L"성채 파수병", L"황금 석궁병"};

std::wstring_view GrowthOverlay(const Stage& stage, Skill skill, UpgradeResult result, wchar_t (&text)[400])
{
    constexpr const wchar_t* names[]{L"J 연속 베기 (첫 타격)", L"K 휩쓸기", L"L 파열"};
    constexpr Move moves[]{Move::Slash1, Move::Sweep, Move::Burst};
    const auto index = static_cast<std::size_t>(skill);
    const auto& player = stage.GetPlayer();
    const auto& growth = player.Progress();
    const int rank = growth.Rank(skill);
    const int next = (std::min)(rank + 1, Growth::MaxRank);
    const auto currentMove = SkillMove(moves[index], rank);
    const auto nextMove = SkillMove(moves[index], next);
    const bool combo = skill == Skill::Combo;
    const int currentTime = combo ? currentMove.total - currentMove.startup - currentMove.active
        : SkillCooldown(skill, rank);
    const int nextTime = combo ? nextMove.total - nextMove.startup - nextMove.active
        : SkillCooldown(skill, next);
    const wchar_t* status = rank == Growth::MaxRank ? L"최대 강화" : growth.Points()>0 ? L"강화 가능" : L"포인트 부족";
    switch (result) {
    case UpgradeResult::Applied: status = L"강화 완료"; break;
    case UpgradeResult::MaxRank: status = L"최대 강화"; break;
    case UpgradeResult::NoPoints: status = L"포인트 부족"; break;
    default: break;
    }
    wchar_t xp[32]{};
    if (growth.Needed() == 0) swprintf_s(xp, L"경험치 최대");
    else swprintf_s(xp, L"경험치 %d/%d", growth.Experience(), growth.Needed());
    swprintf_s(text, L"%ls   강화 %d/%d\n레벨 %d   %ls   포인트 %d   체력 %d   방어 %d\n"
        L"피해 %d → %d     사거리 %.2f → %.2f\n"
        L"%ls %.2f초 → %.2f초  |  %ls\n←/→ 선택     Enter 강화     U 닫기",
        names[index], rank, Growth::MaxRank, growth.Level(), xp, growth.Points(), player.Hp().Maximum(),
        player.Defense(), player.AttackPower(currentMove.damage), player.AttackPower(nextMove.damage),
        currentMove.reach, nextMove.reach, combo ? L"회복" : L"재사용 대기",
        currentTime * Stage::Step, nextTime * Stage::Step, status);
    return text;
}

std::wstring_view TrainingOverlay(const Stage& stage, wchar_t (&text)[200])
{
    if (stage.PracticeCleared()) {
        swprintf_s(text, L"CLEAR\nR: \uB2E4\uC2DC \uB3C4\uC804   |   2: \uCEA0\uD398\uC778");
        return text;
    }

    wchar_t items[112]{}, growth[70]{};
    ItemLine(stage, items);
    GrowthLine(stage, growth);
    swprintf_s(text, L"\uC5F0\uC2B5\uC7A5\n%ls\n%ls\nP: \uB2E4\uC74C L \uB9C8\uBC95\uC9C4 \uCD5C\uB300 \uD655\uC7A5 \uC815\uC9C0/\uC7AC\uC0DD", growth, items);
    return text;
}

std::wstring_view CampaignOverlay(const Campaign& campaign, const wchar_t* notice, wchar_t (&text)[400])
{
    const auto& stage = campaign.World();
    const auto& player = stage.GetPlayer();
    const unsigned seconds = campaign.TotalTicks() / 120;
    switch (campaign.Current()) {
    case Screen::Menu: return {};
    case Screen::Paused:
        swprintf_s(text, L"일시정지\nP 재개     S 저장     I 가방     U 성장\nR 재도전     M 타이틀\n%ls",
            *notice ? notice : L"");
        break;
    case Screen::GameOver: return L"게임 오버\nEnter / R 재도전     M 타이틀";
    case Screen::StageClear:
        return StageClearOverlay(campaign, notice, text);
    case Screen::Clear: return EndingOverlay(campaign, notice, text);
    case Screen::Playing: {
        wchar_t items[112]{}, growth[70]{};
        ItemLine(stage, items);
        GrowthLine(stage, growth);
        const auto& boss = stage.GetBoss();
        const wchar_t* objective = stage.Area() == Region::Field ? L"필드의 적 두 마리를 처치하세요"
            : L"문이 열렸습니다. 오른쪽으로 이동하세요";
        wchar_t bossLine[90]{};
        if (stage.Area() == Region::Field) {
            swprintf_s(bossLine, L"%ls · %ls   |   필드 적을 처치하세요",
                enemyNames[static_cast<std::size_t>(stage.Monsters()[0].Kind())],
                enemyNames[static_cast<std::size_t>(stage.Monsters()[1].Kind())]);
            objective = bossLine;
        }
        if (stage.Area() == Region::Arena) {
            swprintf_s(bossLine, L"%ls  %d/%d   페이즈 %d  %ls", stage.Layout().bossName,
                boss.Hp().Value(), boss.Hp().Maximum(), boss.Phase(),
                boss.State() == BossState::Transition ? L"페이즈 전환"
                : boss.State() == BossState::Tell ? patterns[static_cast<int>(boss.AttackPattern())] : L"");
            objective = bossLine;
        }
        swprintf_s(text, L"%zu/%zu  %ls\n%ls\n체력 %d/%d   K %.1f초   L %.1f초   %02u:%02u   처치 %u\n%ls   %ls\n%ls",
            campaign.Number(), stageDefinitions.size(), stage.Layout().name, objective, player.Hp().Value(),
            player.Hp().Maximum(),
            ((player.SweepCooldown() + 11) / 12) / 10.0, ((player.BurstCooldown() + 11) / 12) / 10.0,
            seconds / 60, seconds % 60, campaign.TotalKills(), growth, notice, items);
        break;
    }
    }
    return text;
}

void CampaignTitle(HWND window, const Campaign& campaign, const std::optional<FrameSample>& sample)
{
    const auto& stage = campaign.World();
    const auto& p = stage.GetPlayer();
    const auto& boss = stage.GetBoss();
    const auto& mobs = stage.Monsters();
    wchar_t title[448]{};
    swprintf_s(title, L"PROJECT ECLIPSE | 구역 %zu/%zu %ls %ls | X %.2f Y %.2f 체력 %d %ls %lc | 근거리 %d %.2f 원거리 %d %.2f | 보스 %d %.2f 페이즈 %d %ls %ls | K %d L %d 처치 %u 틱 %u | %.1f FPS",
        campaign.Number(), stageDefinitions.size(), screens[static_cast<int>(campaign.Current())], regions[static_cast<int>(stage.Area())],
        p.X(), p.Y(), p.Hp().Value(), playerStates[static_cast<int>(p.State())], p.Facing() > 0 ? L'R' : L'L',
        mobs[0].Hp().Value(), mobs[0].X(), mobs[1].Hp().Value(), mobs[1].X(),
        boss.Hp().Value(), boss.X(), boss.Phase(), bossStates[static_cast<int>(boss.State())],
        patterns[static_cast<int>(boss.AttackPattern())], p.SweepCooldown(), p.BurstCooldown(),
        campaign.TotalKills(), campaign.TotalTicks(), sample ? sample->LoopFps() : 0.0);
    SetWindowTextW(window, title);
}

[[noreturn]] void ThrowWin32(const char* operation)
{
    throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), operation);
}

std::filesystem::path SavePath()
{
    PWSTR raw = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> directory(raw, &CoTaskMemFree);
    if (FAILED(result) || !directory) return {};
    return std::filesystem::path(directory.get()) / L"ProjectEclipse" / L"campaign.sav";
}

std::filesystem::path AssetsPath()
{
    std::vector<wchar_t> path(MAX_PATH);
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) return {};
        if (length < path.size()) {
            return std::filesystem::path(path.data()).parent_path() / L"assets";
        }
        path.resize(path.size() * 2);
    }
}

LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE) {
        const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }

    auto* state = reinterpret_cast<WindowState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (state) {
        switch (message) {
        case WM_SIZE:
            state->minimized = wParam == SIZE_MINIMIZED;
            state->width = LOWORD(lParam);
            state->height = HIWORD(lParam);
            return 0;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize = {320, 240};
            return 0;
        }
        case WM_LBUTTONUP:
            state->click=POINT{static_cast<short>(LOWORD(lParam)),static_cast<short>(HIWORD(lParam))};
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                DestroyWindow(window);
                return 0;
            }
            state->keyboard.Set(wParam, true);
            return 0;
        case WM_KEYUP:
            state->keyboard.Set(wParam, false);
            return 0;
        case WM_KILLFOCUS:
            state->keyboard.Reset();
            state->click.reset();
            return 0;
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_NCDESTROY:
            state->handle = nullptr;
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            break;
        }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void UpdateTitle(HWND window, const Stage& stage, bool cubeMode,
    const std::optional<FrameSample>& sample)
{
    wchar_t mode[256]{};
    if (cubeMode) {
        wcscpy_s(mode, L"큐브 | 1/F1 복귀 · 2/F2 연습");
    } else {
        const auto& player = stage.GetPlayer();
        constexpr const wchar_t* states[]{L"대기", L"달리기", L"점프", L"낙하", L"공격", L"회피", L"피격", L"쓰러짐"};
        constexpr const wchar_t* moves[]{L"-", L"J1", L"J2", L"J3", L"K", L"L"};
        constexpr const wchar_t* enemyStates[]{L"대기", L"추격", L"공격 예고", L"타격", L"회복", L"피격", L"쓰러짐"};
        const auto& melee = stage.Monsters()[0];
        const auto& ranged = stage.Monsters()[1];
        swprintf_s(mode, L"연습 | X %+.2f Y %+.2f VY %+.2f | %ls %lc | 체력 %d %ls %ls | K %.1f L %.1f | 근거리 %d %ls 원거리 %d %ls | 처치 %u 투사체 %d",
            player.X(), player.Y(), player.VerticalSpeed(),
            player.Grounded() ? L"지상" : L"공중", player.Facing() > 0 ? L'R' : L'L',
            player.Hp().Value(), states[static_cast<std::size_t>(player.State())],
            moves[static_cast<std::size_t>(player.Swing().Current())],
            player.SweepCooldown() * Stage::Step, player.BurstCooldown() * Stage::Step,
            melee.Hp().Value(), enemyStates[static_cast<std::size_t>(melee.State())],
            ranged.Hp().Value(), enemyStates[static_cast<std::size_t>(ranged.State())], stage.Kills(),
            static_cast<int>(ranged.Shot().active));
    }

    wchar_t telemetry[144]{};
    if (sample) {
        swprintf_s(telemetry, L" | 루프 %.1f FPS / 제출 %.1f | %.2f ms | 화면 가림 %u/%u, %.3f초",
            sample->LoopFps(), sample->SubmitFps(), sample->FrameMilliseconds(),
            sample->occluded, sample->attempts, sample->seconds);
    }
    wchar_t title[448]{};
    swprintf_s(title, L"%ls | %ls%ls", windowTitle, mode, telemetry);
    SetWindowTextW(window, title);
}

int Run(HINSTANCE instance, int show)
{
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = WindowProcedure;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = className;
    if (!RegisterClassExW(&windowClass)) {
        ThrowWin32("RegisterClassExW");
    }

    constexpr DWORD style = WS_OVERLAPPEDWINDOW;
    RECT bounds{0, 0, 1280, 720};
    if (!AdjustWindowRect(&bounds, style, FALSE)) {
        ThrowWin32("AdjustWindowRect");
    }
    WindowState state;
    HWND window = CreateWindowExW(0, className, windowTitle, style, CW_USEDEFAULT, CW_USEDEFAULT,
        bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr, instance, &state);
    if (!window) {
        ThrowWin32("CreateWindowExW");
    }
    state.handle = window;

    RECT client{};
    if (!GetClientRect(window, &client)) {
        ThrowWin32("GetClientRect");
    }
    state.width = static_cast<UINT>(client.right);
    state.height = static_cast<UINT>(client.bottom);
    Renderer renderer(window, state.width, state.height, AssetsPath());
    ShowWindow(window, show);

    using Clock = std::chrono::steady_clock;
    auto previousUpdate = Clock::now();
    auto previousPresent = previousUpdate;
    auto nextFrame = previousUpdate;
    auto nextTitle = previousUpdate;
    Camera camera;
    Stage stage;
    Campaign campaign;
    TitleMenu title;
    bool debugHud=false;
    const auto savePath = SavePath();
    CampaignState saved;
    SaveResult saveStatus = SaveResult::Missing;
    const auto reload = [&] {
        saved = {};
        saveStatus = ReadCampaignSave(savePath, saved);
    };
    reload();
    const wchar_t* saveNotice = L"";
    auto noticeUntil = Clock::time_point{};
    const auto save = [&](const CampaignState& snapshot, bool automatic) {
        const bool success = WriteCampaignSave(savePath, snapshot) == SaveResult::Ok;
        if (success) {
            saved = snapshot;
            saveStatus = SaveResult::Ok;
        }
        saveNotice = success ? (automatic ? L"\uC790\uB3D9 \uC800\uC7A5 \uC644\uB8CC" : L"\uC800\uC7A5 \uC644\uB8CC") : L"\uC800\uC7A5 \uC2E4\uD328";
        noticeUntil = Clock::now() + std::chrono::seconds(4);
        return success;
    };
    FrameStats stats;
    std::optional<FrameSample> lastSample;
    View view = View::Campaign;
    View beforeCube = View::Campaign;
    float rotation = 0.0f;
    float terminalSeconds = 0.0f;
    Panel panel = Panel::None;
    bool guideMenus = false;
    int selectedItem = 0;
    int selectedSkill = 0;
    UpgradeResult upgradeResult = UpgradeResult::None;

    for (;;) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                return static_cast<int>(message.wParam);
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        const bool suspended = state.minimized || state.width == 0 || state.height == 0;
        if (suspended) {
            WaitMessage();
            nextFrame = previousUpdate = previousPresent = Clock::now();
            stats.Reset();
            lastSample.reset();
            continue;
        }

        const auto wait = nextFrame - Clock::now();
        if (wait > Clock::duration::zero()) {
            const auto timeout = std::chrono::ceil<std::chrono::milliseconds>(wait);
            MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(timeout.count()),
                QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            continue;
        }

        renderer.Resize(state.width, state.height);
        const auto now = Clock::now();
        const double elapsed = std::chrono::duration<double>(now - previousUpdate).count();
        previousUpdate = now;

        const auto previousView = view;
        if (state.keyboard.TakeEitherPress(VK_F1, '1')) {
            if (view == View::Cube) view = beforeCube;
            else { beforeCube = view; view = View::Cube; }
        }
        if (state.keyboard.TakeEitherPress(VK_F2, '2')) {
            view = view == View::Training ? View::Campaign : View::Training;
        }
        const bool modeChanged = view != previousView;
        if (state.keyboard.TakeEitherPress(VK_F4, '4') && view != View::Cube) renderer.ToggleCharacterMode();
        if (state.keyboard.TakeEitherPress(VK_F9, '5')) renderer.CycleGraphicsQuality();
        const bool showHelp = state.keyboard.TakeEitherPress(VK_F3, '3');
        const bool showInventory = state.keyboard.TakePress('I');
        const bool showGrowth = state.keyboard.TakePress('U');
        const bool managementAllowed = view == View::Training ? stage.GetPlayer().Hp().Alive()
            : view == View::Campaign && campaign.CanManageItems();
        const bool panelChanged = UpdatePanel(panel, modeChanged, view != View::Cube, managementAllowed,
            showHelp, showInventory, showGrowth);
        if (panelChanged) {
            guideMenus = false;
            upgradeResult = UpgradeResult::None;
            stage.DiscardInput();
            campaign.DiscardInput();
        }
        const bool pickup = state.keyboard.TakePress('E');
        const bool discard = state.keyboard.TakePress(VK_DELETE);
        const int itemX = static_cast<int>(state.keyboard.TakePress(VK_RIGHT)) - state.keyboard.TakePress(VK_LEFT);
        const int itemY = static_cast<int>(state.keyboard.TakePress(VK_DOWN)) - state.keyboard.TakePress(VK_UP);
        const auto previousScreen = campaign.Current();
        const bool jump = state.keyboard.TakePress(VK_SPACE);
        const bool retry = state.keyboard.TakePress('R');
        bool start = state.keyboard.TakePress(VK_RETURN);
        const bool characterSelect = state.keyboard.TakePress('C');
        renderer.SetFloraPreview(false, false, 0);
        const bool changedDebug=state.keyboard.TakePress(VK_F8);
        if(changedDebug) debugHud=!debugHud;
        int menuVertical = title.Page() == TitlePage::Characters ? std::clamp(itemX + itemY, -1, 1) : itemY;
        const auto click=state.click;
        state.click.reset();
        if(click && panel==Panel::None && !panelChanged && view==View::Campaign &&
           previousScreen==Screen::Menu && title.Page()!=TitlePage::ConfirmNew){
            const int item=MenuHit(static_cast<float>(state.width),static_cast<float>(state.height),
                title.Page()==TitlePage::Stages,click->x,click->y,title.Page()==TitlePage::Characters);
            if(item>=0 && (title.Page()!=TitlePage::Characters || item<2)){title.PointAt(item);menuVertical=0;start=true;}
        }
        renderer.SetStageCards(false);
        if(view==View::Training) renderer.SetTrainingHud(debugHud);
        else renderer.SetHudContext(campaign.TotalKills(),campaign.TotalTicks(),debugHud);
        const bool back = state.keyboard.TakePress(VK_BACK);
        const bool confirmNew = state.keyboard.TakePress('Y');
        const bool manualSave = state.keyboard.TakePress('S');
        const bool pause = state.keyboard.TakePress('P');
        if (view == View::Training && pause) renderer.TogglePracticeLHighlight(stage);
        else if (view != View::Training) renderer.ResetPracticeLHighlight();
        const bool menu = state.keyboard.TakePress('M');
        const bool attack = state.keyboard.TakePress('J');
        const bool dodge = state.keyboard.TakePress(VK_SHIFT);
        const bool sweep = state.keyboard.TakePress('K');
        const bool burst = state.keyboard.TakePress('L');
        auto result = PresentResult::Other;
        bool modal = false;
        if (view == View::Cube) {
            const float dt = static_cast<float>(std::min(elapsed, 0.1));
            const int orbit = static_cast<int>(state.keyboard.IsDown('D')) - state.keyboard.IsDown('A');
            const int zoom = static_cast<int>(state.keyboard.IsDown('S')) - state.keyboard.IsDown('W');
            camera.yaw = std::remainder(camera.yaw + static_cast<float>(orbit) * 1.8f * dt, 6.2831853f);
            camera.distance = std::clamp(camera.distance + static_cast<float>(zoom) * 3.0f * dt, 3.2f, 14.0f);
            rotation = std::remainder(rotation + 0.65f * dt, 6.2831853f);
            result = renderer.Draw(camera, rotation);
        } else {
            const bool left = state.keyboard.IsDown('A') || state.keyboard.IsDown(VK_LEFT);
            const bool right = state.keyboard.IsDown('D') || state.keyboard.IsDown(VK_RIGHT);
            const bool practice = view == View::Training;
            const PlayerInput input{static_cast<int>(right) - left, jump, attack, dodge, sweep, burst,
                practice, practice && state.keyboard.IsDown('J'),
                practice && state.keyboard.IsDown('K'), practice && state.keyboard.IsDown('L')};
            if (panel == Panel::Growth) {
                const int next = std::clamp(selectedSkill + itemX, 0, 2);
                if (next != selectedSkill) upgradeResult = UpgradeResult::None;
                selectedSkill = next;
                const auto skill = static_cast<Skill>(selectedSkill);
                if (start && !panelChanged) {
                    upgradeResult = view == View::Training ? stage.Upgrade(skill) : campaign.Upgrade(skill);
                }
                const auto& visible = view == View::Training ? stage : campaign.World();
                wchar_t text[400]{};
                result = renderer.Draw(visible, GrowthOverlay(visible, skill, upgradeResult, text), true,
                    0, false, -1, false, selectedSkill);
                modal = true;
            } else if (panel == Panel::Inventory) {
                const auto& visible = view == View::Training ? stage : campaign.World();
                const int row = std::clamp(selectedItem / 6 + itemY, 0, 4);
                const int col = std::clamp(selectedItem % 6 + itemX, 0, row == 4 ? 2 : 5);
                const int next = row * 6 + col;
                const bool refresh = panelChanged || next != selectedItem || start || discard;
                selectedItem = next;
                if (start && !panelChanged) {
                    if (view == View::Training) stage.ActivateInventorySlot(selectedItem);
                    else campaign.ActivateInventorySlot(selectedItem);
                } else if (discard && !panelChanged) {
                    if (view == View::Training) stage.DiscardInventorySlot(selectedItem);
                    else campaign.DiscardInventorySlot(selectedItem);
                }
                result = renderer.Draw(visible, {}, true, 0, false, selectedItem, refresh);
                modal = true;
            } else if (panel == Panel::Help) {
                const auto& visible = view == View::Training ? stage : campaign.World();
                if (!panelChanged && (itemX || itemY)) guideMenus = itemX > 0 || itemY > 0;
                result = renderer.Draw(visible, guideMenus ? CampaignGuideMenus : CampaignGuide, true);
                modal = true;
            } else if (view == View::Training) {
                if (!panelChanged) {
                    if (retry) stage.RestartPractice(renderer.FloraSelected());
                    else stage.SetFloraPractice(renderer.FloraSelected());
                    if (pickup) stage.PickUp();
                    if (!stage.PracticeCleared()) stage.Advance(elapsed, input);
                }
                wchar_t overlay[200]{};
                const bool practiceCleared = stage.PracticeCleared();
                result = renderer.Draw(stage, TrainingOverlay(stage, overlay), practiceCleared);
            } else {
                if (!panelChanged) {
                    if (previousScreen == Screen::Menu) {
                        if (characterSelect && title.Page() == TitlePage::Main && panel == Panel::None) {
                            title.OpenCharacters(renderer.FloraSelected());
                            start = false;
                        }
                        if (title.Page() != TitlePage::Characters && (start || confirmNew)) reload();
                        switch (title.Update(menuVertical, start, back, confirmNew, saveStatus, saved)) {
                        case TitleAction::ChooseKnight:
                            if (renderer.FloraSelected()) stage.DiscardSkillVisuals();
                            renderer.SelectFlora(false);
                            title.CloseCharacters();
                            break;
                        case TitleAction::ChooseFlora:
                            if (renderer.FloraAvailable()) {
                                if (!renderer.FloraSelected()) stage.DiscardSkillVisuals();
                                renderer.SelectFlora(true);
                                title.CloseCharacters();
                            }
                            break;
                        case TitleAction::Exit:
                            DestroyWindow(window);
                            return 0;
                        case TitleAction::ReplaceSave:
                            if (save(CampaignState{}, false)) campaign.Start();
                            break;
                        case TitleAction::NewGame: campaign.Start(); break;
                        case TitleAction::Continue: campaign.Restore(saved); break;
                        case TitleAction::SelectStage:
                            campaign.Restore(saved);
                            campaign.Select(title.SelectedStage());
                            break;
                        case TitleAction::None: break;
                        }
                        if (campaign.Current() != Screen::Menu) title = {};
                    } else {
                        if (pickup) campaign.PickUp();
                        if (ReturnToCampaignTitle(previousScreen, menu, start)) {
                            campaign.Menu();
                            reload();
                        } else if (manualSave && (previousScreen == Screen::Paused ||
                            previousScreen == Screen::StageClear || previousScreen == Screen::Clear)) {
                            save(campaign.Snapshot(), false);
                        } else if (retry || (start && previousScreen == Screen::GameOver)) {
                            campaign.Retry();
                        } else if (start && previousScreen == Screen::StageClear) {
                            if (campaign.Next()) save(campaign.Snapshot(), true);
                        } else if (pause) {
                            campaign.TogglePause();
                        } else if (!modeChanged && campaign.Advance(elapsed, input)) {
                            save(campaign.Snapshot(), true);
                        }
                    }
                }
                modal = campaign.Current() != Screen::Playing;
                const auto screen = campaign.Current();
                const bool terminal = screen == Screen::Clear || screen == Screen::StageClear || screen == Screen::GameOver;
                terminalSeconds = terminal && previousScreen == screen
                    ? std::min(1.0f, terminalSeconds + static_cast<float>(elapsed)) : 0.0f;
                wchar_t text[400]{};
                const auto notice = Clock::now() < noticeUntil ? saveNotice : L"";
                const bool picker = screen == Screen::Menu && title.Page() == TitlePage::Characters;
                const bool highlightingFlora = picker && title.PreviewFlora();
                const bool previewFlora = highlightingFlora && renderer.FloraAvailable();
                const float previewTime = static_cast<float>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count() % 600000) / 1000;
                renderer.SetFloraPreview(picker, previewFlora, previewTime);
                const auto overlay = terminal && terminalSeconds < 0.42f
                    ? std::wstring_view{} : screen == Screen::Menu ? TitleOverlay(title, saveStatus, saved, notice, text, highlightingFlora && !previewFlora)
                    : modal || debugHud ? CampaignOverlay(campaign, notice, text) : std::wstring_view{};
                renderer.SetHudContext(campaign.TotalKills(),campaign.TotalTicks(),debugHud);
                renderer.SetStageCards(screen==Screen::Menu && title.Page()==TitlePage::Stages);
                result = renderer.Draw(campaign.World(), overlay, modal, terminalSeconds, screen == Screen::Menu);
            }
        }

        const bool occluded = result == PresentResult::Occluded;
        const auto present = Clock::now();
        if (const auto sample = stats.Record(std::chrono::duration<double>(present - previousPresent).count(),
                result == PresentResult::Submitted, occluded)) {
            lastSample = sample;
        }
        previousPresent = present;
        if (changedDebug || modeChanged || previousScreen != campaign.Current() || present >= nextTitle) {
            if (!debugHud && view != View::Cube) { if(changedDebug || modeChanged) SetWindowTextW(window,windowTitle); }
            else if (view == View::Campaign) CampaignTitle(window, campaign, lastSample);
            else UpdateTitle(window, stage, view == View::Cube, lastSample);
            nextTitle = present + std::chrono::milliseconds(100);
        }

        // A real Present can recover even when test-only presents keep reporting occlusion.
        nextFrame = present + std::chrono::milliseconds(occluded ? 100 : modal ? 33 : 0);
    }
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    try {
        return Run(instance, show);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        OutputDebugStringA(error.what());
        MessageBoxW(nullptr, L"\uAC8C\uC784\uC744 \uC2DC\uC791\uD558\uAC70\uB098 \uD45C\uC2DC\uD558\uB294 \uC911 \uC624\uB958\uAC00 \uBC1C\uC0DD\uD588\uC2B5\uB2C8\uB2E4.", windowTitle, MB_OK | MB_ICONERROR);
        return 1;
    }
}


