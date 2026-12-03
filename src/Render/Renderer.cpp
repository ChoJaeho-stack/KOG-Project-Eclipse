#include "Renderer.h"
#include "PlayerSkeletalPose.h"
#include "StageArt.h"
#include "RenderLayout.h"
#include "ShaderBytecode.h"
#include "PngTexture.h"
#include "../Game/Stage.h"
#include "../Platform/CampaignPresentation.h"

#include <DirectXMath.h>

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <optional>
#include <utility>

using Microsoft::WRL::ComPtr;
using namespace DirectX;

#include "MagicEffects.inl"
#include "Flora.inl"

namespace {
constexpr UINT overlayWidth = PanelWidth;
constexpr UINT overlayHeight = OverlayHeight;
constexpr UINT inventoryHeight = InventoryHeight;
constexpr COLORREF panelText = RGB(239, 247, 245);
constexpr COLORREF panelAccent = RGB(255, 224, 157);

struct DeleteGdi {
    void operator()(HGDIOBJ object) const noexcept { DeleteObject(object); }
};

struct DeleteDc {
    void operator()(HDC dc) const noexcept { DeleteDC(dc); }
};

class Selection {
public:
    Selection(HDC dc, HGDIOBJ object) : dc_(dc), old_(SelectObject(dc, object))
    {
        if (!old_ || old_ == HGDI_ERROR) throw std::runtime_error("SelectObject failed");
    }
    ~Selection() { SelectObject(dc_, old_); }
    Selection(const Selection&) = delete;
    Selection& operator=(const Selection&) = delete;
private:
    HDC dc_;
    HGDIOBJ old_;
};

void Check(HRESULT result, const char* operation)
{
    if (FAILED(result)) {
        char code[16]{};
        std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(result));
        throw std::runtime_error(std::string(operation) + " failed (" + code + ")");
    }
}

struct Vertex {
    XMFLOAT3 position;
    XMFLOAT3 color;
};

const std::array<Vertex, 8> cubeVertices{{
    {{-1, -1, -1}, {0.08f, 0.72f, 1.00f}},
    {{-1,  1, -1}, {0.43f, 0.98f, 1.00f}},
    {{ 1,  1, -1}, {0.82f, 0.48f, 1.00f}},
    {{ 1, -1, -1}, {0.39f, 0.24f, 0.94f}},
    {{-1, -1,  1}, {0.02f, 0.46f, 0.57f}},
    {{-1,  1,  1}, {0.28f, 0.95f, 0.56f}},
    {{ 1,  1,  1}, {1.00f, 0.69f, 0.34f}},
    {{ 1, -1,  1}, {0.81f, 0.21f, 0.58f}},
}};

constexpr std::array<unsigned short, 36> cubeIndices{{
    0, 1, 2, 0, 2, 3,
    7, 6, 5, 7, 5, 4,
    4, 5, 1, 4, 1, 0,
    3, 2, 6, 3, 6, 7,
    1, 5, 6, 1, 6, 2,
    4, 0, 3, 4, 3, 7,
}};

const std::array<Vertex, 8> stageVertices{{
    {{-1, -0.64f, -1}, {0.66f, 0.62f, 0.70f}}, {{-1, 0.64f, -1}, {0.88f, 0.88f, 0.94f}},
    {{-0.64f, 1, -1}, {1, 1, 1}}, {{0.64f, 1, -1}, {1, 1, 1}},
    {{1, 0.64f, -1}, {0.92f, 0.92f, 0.98f}}, {{1, -0.64f, -1}, {0.72f, 0.70f, 0.80f}},
    {{0.64f, -1, -1}, {0.62f, 0.61f, 0.72f}}, {{-0.64f, -1, -1}, {0.60f, 0.59f, 0.70f}},
}};
constexpr std::array<unsigned short, 18> stageIndices{{0,1,2, 0,2,3, 0,3,4, 0,4,5, 0,5,6, 0,6,7}};

static_assert(sizeof(StageInstance) == 64);
constexpr UINT stageBufferBytes = sizeof(StageInstance) * StageArt::Capacity;
static_assert(stageBufferBytes <= D3D11_REQ_CONSTANT_BUFFER_ELEMENT_COUNT * 16);

void CreateImmutableBuffer(ID3D11Device* device, UINT bind, UINT bytes,
    const void* data, ID3D11Buffer** buffer)
{
    D3D11_BUFFER_DESC description{};
    description.ByteWidth = bytes;
    description.Usage = D3D11_USAGE_IMMUTABLE;
    description.BindFlags = bind;
    D3D11_SUBRESOURCE_DATA initial{};
    initial.pSysMem = data;
    Check(device->CreateBuffer(&description, &initial, buffer), "Create immutable buffer");
}
}

namespace {
using UiBitmap = std::unique_ptr<std::remove_pointer_t<HBITMAP>, DeleteGdi>;

UiBitmap LoadUiBitmap(const std::filesystem::path& path, LONG width, LONG height)
{
    std::ifstream input(path, std::ios::binary);
    BITMAPFILEHEADER file{};
    BITMAPINFO info{};
    if (!input.read(reinterpret_cast<char*>(&file), sizeof(file)) ||
        !input.read(reinterpret_cast<char*>(&info.bmiHeader), sizeof(info.bmiHeader))) return {};
    const auto& header = info.bmiHeader;
    const DWORD offset = sizeof(file) + sizeof(header);
    const DWORD bytes = static_cast<DWORD>(width * height * 4);
    if (file.bfType != 0x4d42 || file.bfOffBits != offset || file.bfSize != offset + bytes ||
        file.bfReserved1 != 0 || file.bfReserved2 != 0 ||
        header.biSize != sizeof(header) || header.biWidth != width || header.biHeight != height ||
        header.biPlanes != 1 || header.biBitCount != 32 || header.biCompression != BI_RGB ||
        (header.biSizeImage != 0 && header.biSizeImage != bytes) || header.biClrUsed != 0) return {};

    void* bits = nullptr;
    UiBitmap bitmap(CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
    if (!bitmap || !bits || !input.read(static_cast<char*>(bits), bytes) ||
        input.peek() != std::char_traits<char>::eof() || input.bad()) return {};
    return bitmap;
}
}

class Renderer::OverlayRaster {
public:
    explicit OverlayRaster(UINT height = overlayHeight) : dc_(CreateCompatibleDC(nullptr))
    {
        if (!dc_) throw std::runtime_error("Create HUD memory DC failed");

        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = overlayWidth;
        info.bmiHeader.biHeight = -static_cast<LONG>(height);
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        bitmap_.reset(CreateDIBSection(dc_.get(), &info, DIB_RGB_COLORS, &bits, nullptr, 0));
        if (!bitmap_ || !bits) throw std::runtime_error("Create HUD bitmap failed");
        pixels_ = static_cast<std::uint32_t*>(bits);

        font_.reset(CreateFontW(-21, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, HANGEUL_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Malgun Gothic"));
        small_.reset(CreateFontW(-17, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, HANGEUL_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Malgun Gothic"));
        heading_.reset(CreateFontW(-34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, HANGEUL_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Malgun Gothic"));
        if (!font_ || !small_ || !heading_) throw std::runtime_error("Create HUD fonts failed");

        selectedBitmap_.emplace(dc_.get(), bitmap_.get());
        selectedFont_.emplace(dc_.get(), font_.get());
        if (SetBkMode(dc_.get(), TRANSPARENT) == 0 ||
            SetTextColor(dc_.get(), RGB(236, 244, 252)) == CLR_INVALID) {
            throw std::runtime_error("Set HUD text properties failed");
        }
    }

    const std::uint32_t* Rasterize(std::wstring_view text, const Growth* growth = nullptr, int skill = -1)
    {
        const LONG height = growth ? GrowthHeight : overlayHeight;
        Frame(height);
        const int rows = (std::min)(OverlayMaxLines, 1 + static_cast<int>(std::count(text.begin(), text.end(), L'\n')));
        std::size_t begin = 0;
        for (int i = 0; i < rows; ++i) {
            const auto end = text.find(L'\n', begin);
            const auto length = (end == std::wstring_view::npos ? text.size() : end) - begin;
            const auto line = text.substr(begin, length);
            auto row = OverlayRow(i, rows);
            if (growth && i != 0) { row.top += 104; row.bottom += 104; }
            const RECT bounds{18, row.top, overlayWidth - 18, row.bottom};
            if (i == 0) {
                Fill({98, row.bottom + 1, overlayWidth - 98, row.bottom + 2}, 0x0063523e);
                Selection selectHeading(dc_.get(), heading_.get());
                Label(line, bounds, panelAccent);
                if (line == L"PROJECT ECLIPSE") {
                    Icon(137, row.top + 20, ItemKind::Currency, 0xfffee0a0u);
                    Icon(503, row.top + 20, ItemKind::Accessory, 0xffa6e6d7u);
                } else if (line == EndingHeading) {
                    Icon(137, row.top + 20, ItemKind::Accessory, 0xfffee0a0u);
                    Icon(503, row.top + 20, ItemKind::Accessory, 0xfffee0a0u);
                }
            } else {
                const bool selected = !line.empty() && line.front() == L'>';
                if (!line.empty()) Fill({72, row.top, overlayWidth - 72, row.bottom},
                    selected ? 0xf34b4560u : 0xd3253450u);
                if (selected) Fill({72, row.top, 76, row.bottom}, 0xfff6d995u);
                const bool alert = line.find(L"레벨 상승!") != std::wstring_view::npos || selected;
                const bool failure = line.find(L"저장 실패") != std::wstring_view::npos;
                Label(line, bounds, failure ? RGB(255, 167, 153) : alert ? panelAccent : panelText);
            }
            if (end == std::wstring_view::npos) break;
            begin = end + 1;
        }
        if (growth) {
            constexpr const wchar_t* skills[]{L"J  연속 베기", L"K  휩쓸기", L"L  파열"};
            constexpr ItemKind marks[]{ItemKind::Weapon, ItemKind::Armor, ItemKind::Accessory};
            for (int i = 0; i < 3; ++i) {
                const LONG x = 24 + 200 * i;
                const bool selected = i == skill;
                Fill({x, 57, x + 192, 143}, selected ? 0xffe5c17bu : 0xe6495878u);
                Fill({x + 2, 59, x + 190, 141}, selected ? 0xf6444565u : 0xf0243450u);
                Icon(x + 96, 76, marks[i], selected ? 0xffffdfa0u : 0xffa6e6d7u);
                Label(skills[i], {x + 8, 91, x + 184, 115}, selected ? panelAccent : panelText);
                wchar_t rank[32]{};
                swprintf_s(rank, L"강화 %d / %d", growth->Rank(static_cast<Skill>(i)), Growth::MaxRank);
                Label(rank, {x + 8, 115, x + 184, 139}, panelText);
            }
        }
        Flush(height);
        return pixels_;
    }

    const std::uint32_t* RasterizeCards(std::wstring_view text, const std::filesystem::path& assets)
    {
        Frame(overlayHeight);
        {
            Selection heading(dc_.get(), heading_.get());
            Label(L"스테이지 선택", {18,4,622,42}, panelAccent);
        }
        std::array<std::wstring_view,5> lines{};
        for (auto& line : lines) {
            const auto end=text.find(L'\n');
            line=text.substr(0,end);
            if(end==std::wstring_view::npos) break;
            text.remove_prefix(end+1);
        }
        constexpr const wchar_t* art[]{L"ruins.bmp",L"forest.bmp",L"castle.bmp"};
        for(int i=0;i<3;++i){
            const LONG x=20+i*200;
            const auto row=lines[i+1];
            const bool active=!row.empty() && row.front()==L'>';
            Fill({x,45,x+192,141},active?0xffe8c783u:0xff556078u);
            Fill({x+2,47,x+190,139},0xf016233cu);
            DrawArt(assets,art[i],i+1,{x+3,48,x+189,111});
                        const auto status=row.find(L'[');
            const auto tag=status==std::wstring_view::npos?std::wstring_view{}:row.substr(status+1,2);
            Label(stageDefinitions[static_cast<std::size_t>(i)].name,{x+5,112,x+141,138},active?panelAccent:panelText);
            Label(tag,{x+143,112,x+187,138},tag==L"잠김"?RGB(173,181,201):panelAccent);
        }
        Label(lines[4],{16,142,624,166},panelText);
        Flush(overlayHeight);
        return pixels_;
    }

    const std::uint32_t* RasterizeHud(const Stage& stage,int panel,unsigned kills,unsigned seconds,
        const std::filesystem::path& assets, const wchar_t* characterMode, bool flora)
    {
        Frame(HudPanelHeight);
        const auto& p=stage.GetPlayer();
        const auto& g=p.Progress();
        wchar_t value[120]{};
        const auto meter=[&](RECT bounds,int amount,int total,std::uint32_t ink) {
            Fill(bounds,0xff27334eu);
            const LONG length=(bounds.right-bounds.left)*std::clamp(amount,0,(std::max)(total,1))/(std::max)(total,1);
            if(length>0){bounds.right=bounds.left+length;Fill(bounds,ink);}
        };
        if (panel==0) {
            Fill({12,12,119,116},0xffcbb078u);
            if (!flora) DrawArt(assets,L"portrait.bmp",0,{15,15,116,113});
            swprintf_s(value,L"%ls   ·   Lv. %d",flora ? L"플로라" : L"수호 기사",g.Level());
            { Selection heading(dc_.get(),heading_.get()); Label(value,{138,6,625,48},panelAccent,DT_LEFT); }
            swprintf_s(value,flora ? L"체력 %d / %d   ·   %ls" : L"체력 %d / %d   ·   4/F4 %ls",p.Hp().Value(),p.Hp().Maximum(),characterMode);
            Label(value,{139,46,625,76},panelText,DT_LEFT);
            meter({139,82,621,110},p.Hp().Value(),p.Hp().Maximum(),0xffd9657bu);
        } else if(panel==1) {
            { Selection heading(dc_.get(),heading_.get()); Label(stage.Layout().name,{15,8,621,49},panelAccent,DT_RIGHT); }
            const wchar_t* goal=stage.Area()==Region::Field?L"필드의 적을 처치하세요":
                stage.Area()==Region::Passage?L"오른쪽 문으로 이동":
                stage.Area()==Region::Arena?L"보스를 쓰러뜨리세요":L"지역 탐색";
            const auto notice=stage.Notice();
            if(notice.result==ItemResult::PickedUp && !notice.item.Empty()){
                swprintf_s(value,L"%ls 획득",Describe(notice.item.id).name);
                Label(value,{17,49,621,78},panelAccent,DT_RIGHT);
            } else if(stage.RecentLevelUp()) {
                Label(L"레벨 상승", {17,49,621,78},panelAccent,DT_RIGHT);
            } else {
                Label(goal,{17,49,621,78},panelText,DT_RIGHT);
            }
            swprintf_s(value,L"처치 %u   ·   %02u:%02u",kills,seconds/60,seconds%60);
            Label(value,{17,83,621,115},panelText,DT_RIGHT);
        } else if(panel==3) {
            const auto& boss=stage.GetBoss();
            swprintf_s(value,L"%ls   ·   페이즈 %d / 3",stage.Layout().bossName,boss.Phase());
            { Selection heading(dc_.get(),heading_.get()); Label(value,{20,7,620,48},panelAccent); }
            const unsigned shades[]{0xffab88d3u,0xffdfb462u,0xffcf606du};
            meter({21,55,619,80},boss.Hp().Value(),boss.Hp().Maximum(),shades[std::clamp(boss.Phase(),1,3)-1]);
            swprintf_s(value,L"%d / %d",boss.Hp().Value(),boss.Hp().Maximum());
            Label(value,{15,84,625,116},panelText);
        } else {
            constexpr const wchar_t* names[]{L"J 베기",L"K 휩쓸기",L"L 파열",L"Shift 회피"};
            constexpr ItemKind kinds[]{ItemKind::Weapon,ItemKind::Armor,ItemKind::Accessory,ItemKind::Currency};
            const int cooldowns[]{0,p.SweepCooldown(),p.BurstCooldown(),0};
            const int totals[]{1,p.SweepCooldownTotal(),p.BurstCooldownTotal(),1};
            for(int i=0;i<4;++i){
                const LONG x=12+i*126;
                Fill({x,9,x+119,76},0xee253956u);
                Icon(x+18,25,kinds[i],cooldowns[i]>0?0xff8293aau:0xffe7be73u);
                Label(names[i],{x+33,11,x+119,39},panelText,DT_LEFT);
                if(cooldowns[i]>0) swprintf_s(value,L"%.1f초",((cooldowns[i]+11)/12)/10.0);
                else wcscpy_s(value,i==3 && p.State()==PlayerState::Dodge?L"회피 중":i==0 && p.State()==PlayerState::Attack?L"공격 중":L"준비");
                Label(value,{x+5,37,x+115,64},panelAccent);
                meter({x+4,66,x+115,70},totals[i]-cooldowns[i],totals[i],0xffa5b9f4u);
            }
            unsigned potions=0;
            for(const auto& item:stage.Items().inventory.Slots())
                if(item.id==ItemId::Potion || item.id==ItemId::GreaterPotion) potions+=item.quantity;
            const auto gold=stage.Items().gold;
            if(gold<10000000) swprintf_s(value,L"G %llu",static_cast<unsigned long long>(gold));
            else swprintf_s(value,L"G %.2g",static_cast<double>(gold));
            Label(value,{516,8,632,36},panelAccent);
            swprintf_s(value,L"물약 %u",potions);
            Label(value,{516,41,632,69},panelText);
            swprintf_s(value,L"EXP   %d / %d",g.Experience(),g.Needed());
            Label(value,{14,77,628,103},panelText);
            meter({14,106,626,117},g.Needed()?g.Experience():1,g.Needed()?g.Needed():1,0xffe0bd75u);
        }
        Flush(HudPanelHeight);
        return pixels_;
    }

    const std::uint32_t* RasterizeBag(const Stage& stage, std::size_t selection)
    {
        const auto& items = stage.Items();
        const auto bonus = items.equipment.Bonuses();
        constexpr LONG cell = 46, pitch = 50;
        constexpr COLORREF cream = panelText;
        constexpr COLORREF accent = panelAccent;
        constexpr std::uint32_t rim[]{0x00566a82, 0x004b9fd5, 0x00dfaa5c};
        const auto slotAt = [&](std::size_t i) {
            if (i < Inventory::Capacity) return items.inventory.Slots()[i];
            const auto id = items.equipment.Slots()[i - Inventory::Capacity];
            return ItemStack{id, id == ItemId::None ? 0u : 1u};
        };
        const auto cellAt = [&](std::size_t i) {
            const bool gear = i >= Inventory::Capacity;
            const LONG col = static_cast<LONG>(gear ? i - Inventory::Capacity : i % 6);
            const LONG row = static_cast<LONG>(i / 6);
            const LONG left = 20 + col * pitch;
            const LONG top = 77 + row * pitch + (gear ? 29 : 0);
            return RECT{left, top, left + cell, top + cell};
        };
        Frame(inventoryHeight);
        Fill({326, 72, 622, 358}, 0x001e2b40);
        Fill({18, 361, 622, 362}, 0x0063523e);
        for (std::size_t i = 0; i < Inventory::Capacity + Equipment::Capacity; ++i) {
            const RECT b = cellAt(i);
            const auto slot = slotAt(i);
            Fill(b, i == selection ? 0x00f2c177 : rim[static_cast<int>(Describe(slot.id).rarity)]);
            Fill({b.left + 2, b.top + 2, b.right - 2, b.bottom - 2}, i == selection ? 0x003d2d35 : 0x00202d40);
        }
        {
            Selection selectHeading(dc_.get(), heading_.get());
            Label(L"인벤토리", {19, 9, 306, 52}, accent, DT_LEFT);
        }
        Label(L"가방", {20, 51, 321, 74}, cream, DT_LEFT);
        Label(L"장비 · 무기 / 방어구 / 장신구", {20, 277, 316, 304}, accent, DT_LEFT);
        wchar_t line[128]{};
        swprintf_s(line, L"골드 %llu", static_cast<unsigned long long>(items.gold));
        Label(line, {327, 13, 620, 38}, accent, DT_LEFT);
        swprintf_s(line, L"회복 물약 %u", items.inventory.Count(ItemId::Potion) + items.inventory.Count(ItemId::GreaterPotion));
        Label(line, {327, 41, 620, 66}, cream, DT_LEFT);
        for (std::size_t i = 0; i < Inventory::Capacity + Equipment::Capacity; ++i) {
            const RECT b = cellAt(i);
            const auto stack = slotAt(i);
            const auto& item = Describe(stack.id);
            const COLORREF ink = item.rarity == Rarity::Heroic ? accent
                : item.rarity == Rarity::Rare ? RGB(116, 204, 252) : cream;
            if (!stack.Empty()) {
                const auto color = 0xff000000u | (GetRValue(ink) << 16) | (GetGValue(ink) << 8) | GetBValue(ink);
                Icon((b.left + b.right) / 2, b.top + 19, item.kind, color, static_cast<int>(stack.id));
            } else if (i >= Inventory::Capacity) {
                constexpr ItemKind slotKinds[]{ItemKind::Weapon, ItemKind::Armor, ItemKind::Accessory};
                Icon((b.left + b.right) / 2, b.top + 23, slotKinds[i - Inventory::Capacity], 0xff647d7du);
            }
            if (stack.quantity > 1) {
                swprintf_s(line, L"%u", stack.quantity);
                Label(line, {b.left + 3, b.top + 24, b.right - 4, b.bottom - 1}, cream, DT_RIGHT);
            }
        }
        swprintf_s(line, L"공격 +%d  방어 +%d  체력 %d/%d", bonus.attack, bonus.defense,
            stage.GetPlayer().Hp().Value(), stage.GetPlayer().Hp().Maximum());
        Label(line, {336, 81, 613, 110}, cream, DT_LEFT);
        const auto chosen = slotAt(selection);
        if (chosen.Empty()) {
            Label(L"빈 슬롯", {336, 127, 613, 155}, accent, DT_LEFT);
        } else {
            const auto& item = Describe(chosen.id);
            constexpr const wchar_t* grades[]{L"일반", L"희귀", L"영웅"};
            Label(item.name, {336, 124, 613, 153}, accent, DT_LEFT);
            Label(grades[static_cast<int>(item.rarity)], {336, 154, 613, 178}, cream, DT_LEFT);
            SetInk(cream);
            Selection bodyFont(dc_.get(), small_.get());
            RECT description{336, 185, 611, 235};
            if (!DrawTextW(dc_.get(), item.description, -1, &description, DT_WORDBREAK | DT_NOPREFIX)) {
                throw std::runtime_error("Draw item description failed");
            }
            if (item.kind != ItemKind::Potion) {
                const auto slot = static_cast<std::size_t>(SlotFor(item.kind));
                const bool equipped = selection >= Inventory::Capacity;
                const auto compared = equipped ? ItemId::None : items.equipment.Slots()[slot];
                const auto& old = Describe(equipped ? chosen.id : compared);
                const auto& next = Describe(equipped ? ItemId::None : chosen.id);
                swprintf_s(line, L"현재 장비  %ls", old.name);
                Label(line, {336, 239, 613, 265}, cream, DT_LEFT);
                swprintf_s(line, L"공격 %+d  방어 %+d  체력 %+d", next.bonus.attack - old.bonus.attack,
                    next.bonus.defense - old.bonus.defense, next.bonus.health - old.bonus.health);
                Label(line, {336, 271, 613, 298}, accent, DT_LEFT);
            } else {
                swprintf_s(line, L"사용 · 체력 %d 회복", item.heal);
                Label(line, {336, 244, 613, 270}, accent, DT_LEFT);
            }
        }
        const auto notice = stage.Notice();
        const wchar_t* status = L"";
        switch (notice.result) {
        case ItemResult::BagFull: status = L"가방이 가득 찼습니다"; break;
        case ItemResult::GroundFull: status = L"바닥에 공간이 없습니다"; break;
        case ItemResult::HealthFull: status = L"체력이 가득 찼습니다"; break;
        case ItemResult::Equipped: status = L"장착 완료"; break;
        case ItemResult::Unequipped: status = L"장착 해제"; break;
        case ItemResult::Consumed: status = L"물약 사용"; break;
        case ItemResult::Discarded: status = L"바닥에 내려놓았습니다"; break;
        default: break;
        }
        Label(status, {336, 319, 613, 350}, accent, DT_LEFT);
        Label(L"방향키 선택     Enter 장착·사용·해제     Del 버리기     I 닫기",
            {12, 368, 628, 398}, cream);
        Flush(inventoryHeight);
        return pixels_;
    }

#ifdef ECLIPSE_VERIFY_UI
    bool HasKoreanGlyphs() const
    {
        constexpr wchar_t sample[] = L"황폐한 유적 어둠의 숲 잊혀진 성채 회복 물약 강화";
        std::array<WORD, std::size(sample) - 1> glyphs{};
        return GetGlyphIndicesW(dc_.get(), sample, static_cast<int>(glyphs.size()), glyphs.data(),
            GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR &&
            std::none_of(glyphs.begin(), glyphs.end(), [](WORD glyph) { return glyph == 0xffff; });
    }
    bool TextFits() const noexcept { return !textClipped_; }
#endif

private:
    void DrawArt(const std::filesystem::path& assets,const wchar_t* file,int slot,RECT target)
    {
        if (!triedArt_[slot] && !assets.empty()) {
            triedArt_[slot]=true;
            const auto path=assets / L"ui18" / file;
            art_[slot] = LoadUiBitmap(path, slot == 0 ? 104 : 192, slot == 0 ? 104 : 100);
        }
        if(!art_[slot]) return;
        if(!artDc_) artDc_.reset(CreateCompatibleDC(nullptr));
        if(!artDc_) return;
        BITMAP info{};
        if(!GetObjectW(art_[slot].get(),sizeof(info),&info)) return;
        Selection image(artDc_.get(),art_[slot].get());
        GdiFlush();
        const int previousMode=SetStretchBltMode(dc_.get(),HALFTONE);
        SetBrushOrgEx(dc_.get(),0,0,nullptr);
        const BOOL drawn = StretchBlt(dc_.get(),target.left,target.top,target.right-target.left,target.bottom-target.top,
            artDc_.get(),0,0,info.bmWidth,info.bmHeight,SRCCOPY);
        if(previousMode) SetStretchBltMode(dc_.get(),previousMode);
        if (!drawn) return;
        GdiFlush();
        for(LONG y=target.top;y<target.bottom;++y)
            for(LONG x=target.left;x<target.right;++x) pixels_[y*overlayWidth+x]|=0xff000000u;
    }

    std::array<std::unique_ptr<std::remove_pointer_t<HBITMAP>, DeleteGdi>,4> art_;
    std::unique_ptr<std::remove_pointer_t<HDC>, DeleteDc> artDc_;
    std::array<bool,4> triedArt_{};
    void Flush(LONG height)
    {
        if (!GdiFlush()) throw std::runtime_error("Flush panel drawing failed");
        for (auto* pixel = pixels_; pixel != pixels_ + height * overlayWidth; ++pixel) {
            if ((*pixel & 0xff000000u) == 0) *pixel |= 0xff000000u;
        }
    }

    void Icon(LONG x, LONG y, ItemKind kind, std::uint32_t color, int variant = 0)
    {
        for (LONG dy = -12; dy <= 12; ++dy) for (LONG dx = -12; dx <= 12; ++dx) {
            const LONG radial = dx * dx + dy * dy;
            const LONG diagonal = std::abs(dx + dy);
            bool draw = false;
            switch (kind) {
            case ItemKind::Currency: draw = radial < 135 && (dx - 4) * (dx - 4) + (dy + 4) * (dy + 4) > 64; break;
            case ItemKind::Potion:
                draw = ((dx * dx + (dy - 4) * (dy - 4) <= 58 && dy >= -3) ||
                    (std::abs(dx) <= 3 && dy >= -10 && dy < -3));
                if (variant == static_cast<int>(ItemId::GreaterPotion) && radial < 8) draw = false;
                break;
            case ItemKind::Weapon: draw = (diagonal <= 2 + (variant % 3) && dx - dy > -12 && radial < 141) ||
                (std::abs(dx - dy + 7) <= 1 && diagonal <= 7); break;
            case ItemKind::Armor: draw = std::abs(dx) < 9 - (std::max)(0L, dy) / 2 && dy > -8 &&
                dy < 10 && (std::abs(dx) > 3 - (variant % 3) || std::abs(dy) > 4); break;
            case ItemKind::Accessory: draw = (radial <= 84 && radial >= 44) ||
                (std::abs(dx) + std::abs(dy + 8) <= 5 + variant % 3); break;
            }
            if (draw) pixels_[(y + dy) * overlayWidth + x + dx] = color;
        }
    }

    void Fill(RECT bounds, std::uint32_t color)
    {
        for (LONG y = bounds.top; y < bounds.bottom; ++y) {
            auto* row = pixels_ + y * overlayWidth;
            std::fill(row + bounds.left, row + bounds.right, color);
        }
    }

    void Frame(LONG height)
    {
        Fill({0, 0, overlayWidth, height}, 0xeaaa8b55u);
        for (LONG y = 3; y < height - 3; ++y) {
            const auto shade = static_cast<std::uint32_t>(y * 10 / height);
            Fill({2, y, overlayWidth - 2, y + 1}, 0xe416223bu + shade * 0x00010101u);
        }
        for (const LONG x : {4L, static_cast<LONG>(overlayWidth) - 30}) {
            Fill({x, 3, x + 26, 5}, 0x00eac080);
            Fill({x, height - 5, x + 26, height - 3}, 0x00eac080);
        }
    }

    void Label(std::wstring_view label, RECT bounds, COLORREF color, UINT align = DT_CENTER)
    {
        if (label.empty()) return;
        SetInk(color);
        SIZE extent{};
        if (!GetTextExtentPoint32W(dc_.get(), label.data(), static_cast<int>(label.size()), &extent)) {
            throw std::runtime_error("Measure panel text failed");
        }
        std::optional<Selection> reduced;
        if (extent.cx > bounds.right - bounds.left) {
            reduced.emplace(dc_.get(), small_.get());
#ifdef ECLIPSE_VERIFY_UI
            if (!GetTextExtentPoint32W(dc_.get(), label.data(), static_cast<int>(label.size()), &extent) ||
                extent.cx > bounds.right - bounds.left) {
                textClipped_ = true;
                std::fprintf(stderr, "Panel text too wide: %ld / %ld (%zu code units)\n",
                    extent.cx, bounds.right - bounds.left, label.size());
            }
#endif
        }
        if (!DrawTextW(dc_.get(), label.data(), static_cast<int>(label.size()), &bounds,
                align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS)) {
            throw std::runtime_error("Draw panel text failed");
        }
    }
    void SetInk(COLORREF color)
    {
        if (SetTextColor(dc_.get(), color) == CLR_INVALID) throw std::runtime_error("Set HUD text color failed");
    }

    std::unique_ptr<std::remove_pointer_t<HDC>, DeleteDc> dc_;
    std::unique_ptr<std::remove_pointer_t<HBITMAP>, DeleteGdi> bitmap_;
    std::unique_ptr<std::remove_pointer_t<HFONT>, DeleteGdi> font_;
    std::unique_ptr<std::remove_pointer_t<HFONT>, DeleteGdi> small_;
    std::unique_ptr<std::remove_pointer_t<HFONT>, DeleteGdi> heading_;
    // Restore the DC selections before deleting the font, bitmap or DC.
    std::optional<Selection> selectedBitmap_;
    std::optional<Selection> selectedFont_;
    std::uint32_t* pixels_ = nullptr;
#ifdef ECLIPSE_VERIFY_UI
    bool textClipped_ = false;
#endif
};

#ifdef ECLIPSE_VERIFY_UI
bool Renderer::VerifyOverlayText(std::wstring_view text)
{
    if (std::count(text.begin(), text.end(), L'\n') >= OverlayMaxLines) return false;
    OverlayRaster raster;
    raster.Rasterize(text);
    return raster.HasKoreanGlyphs() && raster.TextFits();
}

bool Renderer::VerifyPanelRaster()
{
    DWORD before = 0, peak = 0;
    bool readable = true;
    Loadout items;
    items.inventory.Add({ItemId::GreaterPotion, 9});
    items.inventory.Add({ItemId::RegentPlate, 1});
    items.gold = UINT64_MAX;
    Stage stage(false, StageId::Ruins, items);
    // The first draw initializes process-wide GDI font state before the baseline.
    for (int repeat = -1; repeat < 4; ++repeat) {
        if (repeat == 0) before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
        OverlayRaster ui, bag(InventoryHeight), growth(GrowthHeight);
        const auto* pixels = ui.Rasterize(L"PROJECT ECLIPSE\n> 새 게임   ·   ↑/↓ 선택  Enter 확인\n"
            L"이어하기  [저장 접근 불가]\n스테이지 선택\n종료   ·   2/F2 연습   3/F3 조작법");
        const bool glyphs = ui.HasKoreanGlyphs();
        const bool alpha = (pixels[8 * PanelWidth + 8] >> 24) < 255;
        if (!glyphs || !alpha) std::fprintf(stderr, "Glyph availability %d, background alpha %d\n", glyphs, alpha);
        readable = readable && glyphs && ui.TextFits() && alpha;
        ui.Rasterize(L"조작법   3/F3 닫기 · 4/F4 2D·3D\nA/D 또는 ←/→ 이동     Space 점프\n"
            L"J 연속 베기   Shift 회피   K 휩쓸기   L 파열\n"
            L"E 획득   I 가방   U 성장   P 일시정지   S 저장\n"
            L"R 재도전   M 타이틀   1/F1 큐브   2/F2 연습   5/F9 품질");
        readable = readable && ui.TextFits();
        bag.RasterizeBag(stage, 0);
        bag.RasterizeBag(stage, 1);
        growth.Rasterize(L"L 파열 강화 4/5\n레벨 20   경험치 최대   포인트 12   체력 250   방어 24\n"
            L"피해 90 → 96   사거리 2.65 → 2.77\n재사용 대기 4.00초 → 3.60초  |  포인트 1 필요\n"
            L"←/→ 선택     Enter 강화     U 닫기", &stage.GetPlayer().Progress(), 2);
        readable = readable && bag.TextFits() && growth.TextFits();
        if (repeat >= 0) peak = (std::max)(peak, GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS));
    }
    const DWORD after = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    if (before != after || peak <= before) std::fprintf(stderr, "GDI handles: %lu -> %lu -> %lu\n", before, peak, after);
    return readable && before == after && peak > before;
}
#endif

Renderer::Renderer(HWND window, UINT width, UINT height, const std::filesystem::path& assets)
    : assets_(assets)
{
    wchar_t quality[2]{};
    allowMsaa_ = GetEnvironmentVariableW(L"ECLIPSE_MSAA", quality, 2) != 1 || quality[0] != L'0';
    const D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    HRESULT result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        levels, 2, D3D11_SDK_VERSION, &device_, nullptr, &context_);
    if (result == E_INVALIDARG) {
        result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
            levels + 1, 1, D3D11_SDK_VERSION, &device_, nullptr, &context_);
    }
    Check(result, "D3D11CreateDevice");

    ComPtr<IDXGIDevice> dxgiDevice;
    Check(device_.As(&dxgiDevice), "Query IDXGIDevice");
    ComPtr<IDXGIAdapter> adapter;
    Check(dxgiDevice->GetAdapter(&adapter), "Get DXGI adapter");
    ComPtr<IDXGIFactory2> factory;
    Check(adapter->GetParent(IID_PPV_ARGS(&factory)), "Get DXGI factory");

    DXGI_SWAP_CHAIN_DESC1 description{};
    description.Width = width;
    description.Height = height;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.BufferCount = 2;
    description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    Check(factory->CreateSwapChainForHwnd(device_.Get(), window, &description,
        nullptr, nullptr, &swapChain_), "CreateSwapChainForHwnd");
    Check(factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER), "MakeWindowAssociation");
    CreatePipeline();
    CreateTargets(width, height);
    if (!assets_.empty()) {
        LoadPlayerSprites();
        enemySprites_.Load(device_.Get(), assets_ / L"enemies_processed");
    }
}

#ifdef ECLIPSE_VERIFY_STAGE
Renderer::Renderer(UINT width, UINT height, const std::filesystem::path& assets) : assets_(assets)
{
    Check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
        D3D11_SDK_VERSION,&device_,nullptr,&context_),"Create windowless stage device");
    CreatePipeline();
    CreateTargets(width,height);
    if (!assets_.empty()) LoadPlayerSprites();
    enemySprites_.Load(device_.Get(), assets_ / L"enemies_processed");
}

std::vector<unsigned char> Renderer::ReadStagePixels()
{
    ComPtr<ID3D11Resource> color;
    renderTarget_->GetResource(&color);
    D3D11_TEXTURE2D_DESC d{};
    d.Width=static_cast<UINT>(viewport_.Width);
    d.Height=static_cast<UINT>(viewport_.Height);
    d.ArraySize=d.MipLevels=d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    d.Usage=D3D11_USAGE_STAGING;
    d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> read;
    Check(device_->CreateTexture2D(&d,nullptr,&read),"Create stage readback");
    context_->OMSetRenderTargets(0,nullptr,nullptr);
    context_->CopyResource(read.Get(),color.Get());
    std::vector<unsigned char> pixels(static_cast<std::size_t>(d.Width)*d.Height*4);
    D3D11_MAPPED_SUBRESOURCE data{};
    Check(context_->Map(read.Get(),0,D3D11_MAP_READ,0,&data),"Map stage readback");
    for(UINT row=0;row<d.Height;++row)
        std::memcpy(pixels.data()+static_cast<std::size_t>(row)*d.Width*4,
            static_cast<const unsigned char*>(data.pData)+static_cast<std::size_t>(row)*data.RowPitch,d.Width*4);
    context_->Unmap(read.Get(),0);
    return pixels;
}
#endif

Renderer::~Renderer() = default;

void Renderer::CreatePipeline()
{
    using namespace ShaderBytecode;
    Check(device_->CreateVertexShader(VSEnemy,sizeof(VSEnemy),nullptr,&enemyVs_),"Create enemy shader");
    Check(device_->CreateVertexShader(VSMain, sizeof(VSMain),
        nullptr, &vertexShader_), "CreateVertexShader");
    Check(device_->CreateVertexShader(VSStage, sizeof(VSStage),
        nullptr, &stageShader_), "Create stage vertex shader");
    Check(device_->CreatePixelShader(PSMain, sizeof(PSMain),
        nullptr, &pixelShader_), "CreatePixelShader");
    Check(device_->CreateVertexShader(VSOverlay, sizeof(VSOverlay),
        nullptr, &overlayVs_), "Create overlay vertex shader");
    Check(device_->CreatePixelShader(PSOverlay, sizeof(PSOverlay),
        nullptr, &overlayPs_), "Create overlay pixel shader");
    constexpr float fades[]{.58f,.71f,.84f,.93f};
    for(unsigned i=0;i<panelFades_.size();++i){
        const float value[]{fades[i],0,0,0};
        CreateImmutableBuffer(device_.Get(),D3D11_BIND_CONSTANT_BUFFER,sizeof(value),value,panelFades_[i].GetAddressOf());
    }
    Check(device_->CreateVertexShader(VSSprite, sizeof(VSSprite), nullptr, &spriteVs_), "Create sprite vertex shader");
    Check(device_->CreatePixelShader(PSPlayerHD, sizeof(PSPlayerHD), nullptr, &playerHdPs_), "Create HD sprite pixel shader");
    Check(device_->CreateVertexShader(VSMagic, sizeof(VSMagic), nullptr, &magicVs_), "Create magic vertex shader");
    Check(device_->CreatePixelShader(PSMagic, sizeof(PSMagic), nullptr, &magicPs_), "Create magic pixel shader");
    D3D11_BUFFER_DESC magicBuffer{};
    magicBuffer.ByteWidth = sizeof(EffectQuad) * MagicCapacity;
    magicBuffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    magicBuffer.Usage = D3D11_USAGE_DEFAULT;
    Check(device_->CreateBuffer(&magicBuffer, nullptr, &magicConstants_), "Create magic constants");
    Check(device_->CreateVertexShader(VSFlora, sizeof(VSFlora), nullptr, &floraVs_), "Create Flora vertex shader");
    Check(device_->CreatePixelShader(PSFlora, sizeof(PSFlora), nullptr, &floraPs_), "Create Flora pixel shader");
    D3D11_BUFFER_DESC floraBuffer{};
    floraBuffer.ByteWidth = sizeof(FloraQuad) * FloraCapacity;
    floraBuffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    floraBuffer.Usage = D3D11_USAGE_DEFAULT;
    Check(device_->CreateBuffer(&floraBuffer, nullptr, &floraConstants_), "Create Flora constants");
    D3D11_BUFFER_DESC hdLight{};
    hdLight.ByteWidth = 16;
    hdLight.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    hdLight.Usage = D3D11_USAGE_DEFAULT;
    Check(device_->CreateBuffer(&hdLight, nullptr, &playerHdLight_), "Create HD light constants");
    Check(device_->CreateVertexShader(VSForest, sizeof(VSForest), nullptr, &forestVs_), "Create forest vertex shader");
    Check(device_->CreatePixelShader(PSGuardian, sizeof(PSGuardian), nullptr, &guardianPs_), "Create guardian pixel shader");
    Check(device_->CreatePixelShader(PSForest, sizeof(PSForest), nullptr, &forestPs_), "Create forest pixel shader");
    CreateOverlaySurface(overlayHeight, overlayTexture_, overlayView_);
    D3D11_SAMPLER_DESC sampler{};
    sampler.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.MaxAnisotropy = 1;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    Check(device_->CreateSamplerState(&sampler, &overlaySampler_), "Create overlay sampler");
    D3D11_BLEND_DESC blend{};
    auto& target = blend.RenderTarget[0];
    target.BlendEnable = TRUE;
    target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOp = D3D11_BLEND_OP_ADD;
    target.SrcBlendAlpha = D3D11_BLEND_ONE;
    target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    Check(device_->CreateBlendState(&blend, &overlayBlend_), "Create panel blend state");
    target.SrcBlend = D3D11_BLEND_ONE;
    Check(device_->CreateBlendState(&blend, &spriteBlend_), "Create sprite blend state");
    D3D11_DEPTH_STENCIL_DESC spriteDepth{};
    spriteDepth.DepthEnable = TRUE;
    spriteDepth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    spriteDepth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    spriteDepth.FrontFace = spriteDepth.BackFace =
        {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_ALWAYS};
    Check(device_->CreateDepthStencilState(&spriteDepth, &spriteDepth_), "Create sprite depth state");

    const D3D11_INPUT_ELEMENT_DESC elements[]{
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    Check(device_->CreateInputLayout(elements, 2, VSMain, sizeof(VSMain),
        &inputLayout_), "CreateInputLayout");

    CreateImmutableBuffer(device_.Get(), D3D11_BIND_VERTEX_BUFFER,
        sizeof(Vertex) * static_cast<UINT>(cubeVertices.size()), cubeVertices.data(), &vertices_);
    CreateImmutableBuffer(device_.Get(), D3D11_BIND_INDEX_BUFFER,
        sizeof(unsigned short) * static_cast<UINT>(cubeIndices.size()), cubeIndices.data(), &indices_);
    CreateImmutableBuffer(device_.Get(), D3D11_BIND_VERTEX_BUFFER,
        sizeof(Vertex) * static_cast<UINT>(stageVertices.size()), stageVertices.data(), &stageVertices_);
    CreateImmutableBuffer(device_.Get(), D3D11_BIND_INDEX_BUFFER,
        sizeof(unsigned short) * static_cast<UINT>(stageIndices.size()), stageIndices.data(), &stageIndices_);

    D3D11_BUFFER_DESC constants{};
    constants.ByteWidth = sizeof(XMFLOAT4X4);
    constants.Usage = D3D11_USAGE_DEFAULT;
    constants.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    Check(device_->CreateBuffer(&constants, nullptr, &constants_), "Create constant buffer");
    constants.ByteWidth = stageBufferBytes;
    constants.Usage = D3D11_USAGE_DYNAMIC;
    constants.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    Check(device_->CreateBuffer(&constants, nullptr, &instances_), "Create stage instance buffer");

    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    context_->IASetInputLayout(inputLayout_.Get());
    context_->IASetVertexBuffers(0, 1, vertices_.GetAddressOf(), &stride, &offset);
    context_->IASetIndexBuffer(indices_.Get(), DXGI_FORMAT_R16_UINT, 0);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetConstantBuffers(0, 1, constants_.GetAddressOf());
    context_->VSSetConstantBuffers(1, 1, instances_.GetAddressOf());
    context_->PSSetShader(pixelShader_.Get(), nullptr, 0);
}

void Renderer::CreateTargets(UINT width, UINT height)
{
    if (!device_ || !context_ || !width || !height)
        throw std::runtime_error("Invalid DirectX render target dimensions or device");
    ComPtr<ID3D11Texture2D> backBuffer;
#ifdef ECLIPSE_VERIFY_STAGE
    if (!swapChain_) {
        D3D11_TEXTURE2D_DESC color{};
        color.Width=width;
        color.Height=height;
        color.ArraySize=color.MipLevels=color.SampleDesc.Count=1;
        color.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        color.BindFlags=D3D11_BIND_RENDER_TARGET;
        Check(device_->CreateTexture2D(&color,nullptr,&backBuffer),"Create windowless stage color");
    } else
#endif
    {
        Check(swapChain_->GetBuffer(0, IID_PPV_ARGS(&backBuffer)), "Get swap chain buffer");
    }
    ComPtr<ID3D11RenderTargetView> nextRenderTarget;
    Check(device_->CreateRenderTargetView(backBuffer.Get(), nullptr, &nextRenderTarget),
        "CreateRenderTargetView");

    D3D11_TEXTURE2D_DESC depth{};
    depth.Width = width;
    depth.Height = height;
    depth.MipLevels = 1;
    depth.ArraySize = 1;
    depth.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depth.SampleDesc.Count = 1;
    depth.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ComPtr<ID3D11Texture2D> depthTexture;
    Check(device_->CreateTexture2D(&depth, nullptr, &depthTexture), "Create depth texture");
    ComPtr<ID3D11DepthStencilView> nextDepthView;
    Check(device_->CreateDepthStencilView(depthTexture.Get(), nullptr, &nextDepthView),
        "CreateDepthStencilView");

    renderTarget_ = std::move(nextRenderTarget);
    depthView_ = std::move(nextDepthView);
    viewport_.Width = static_cast<float>(width);
    viewport_.Height = static_cast<float>(height);
    viewport_.MaxDepth = 1.0f;
    context_->RSSetViewports(1, &viewport_);
}

void Renderer::Resize(UINT width, UINT height)
{
    // WM_SIZE can report 0x0 while minimized. Keep the last valid targets until
    // a non-zero client size arrives, avoiding invalid ResizeBuffers/CreateTexture calls.
    if (!width || !height || !device_ || !context_) return;
    if (width == static_cast<UINT>(viewport_.Width) && height == static_cast<UINT>(viewport_.Height)) {
        return;
    }
    context_->OMSetRenderTargets(0, nullptr, nullptr);
    renderTarget_.Reset();
    depthView_.Reset();
    msaa_ = {};
    triedMsaa_ = useMsaa_ = false;
#ifdef ECLIPSE_VERIFY_STAGE
    if (swapChain_)
#endif
        Check(swapChain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0), "ResizeBuffers");
    CreateTargets(width, height);
}

ID3D11RenderTargetView* Renderer::SceneTarget() const noexcept
{
    return useMsaa_ ? msaa_.target.Get() : renderTarget_.Get();
}

ID3D11DepthStencilView* Renderer::SceneDepth() const noexcept
{
    return useMsaa_ ? msaa_.depth.Get() : depthView_.Get();
}

void Renderer::ResolveScene()
{
    if (!useMsaa_ || !context_ || !renderTarget_ || !msaa_.color || !msaa_.target) {
        useMsaa_ = false;
        return;
    }
    ComPtr<ID3D11Resource> output;
    renderTarget_->GetResource(&output);
    msaa_.Resolve(context_.Get(),output.Get());
    useMsaa_=false;
}

void Renderer::BeginFrame(const float* color, bool msaa)
{
    constexpr float background[]{0.025f, 0.04f, 0.075f, 1.0f};
    msaa = msaa && allowMsaa_;
    if (msaa && !triedMsaa_) {
        triedMsaa_=true;
        msaa_.Create(device_.Get(),static_cast<UINT>(viewport_.Width),static_cast<UINT>(viewport_.Height));
    }
    useMsaa_=msaa && msaa_.target;
    auto* target=SceneTarget();
    context_->OMSetRenderTargets(1, &target, SceneDepth());
    context_->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    context_->ClearRenderTargetView(target, color ? color : background);
    context_->ClearDepthStencilView(SceneDepth(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    context_->PSSetShader(pixelShader_.Get(), nullptr, 0);
}

void Renderer::DrawOverlay(std::wstring_view text, bool modal)
{
    if (text.empty() || viewport_.Width <= 16.0f || viewport_.Height <= 16.0f) return;
    if (text != std::wstring_view(overlayText_) || stageCards_ != overlayWasCards_) {
        if (!overlayRaster_) overlayRaster_ = std::make_unique<OverlayRaster>();
        const auto* bits = stageCards_ ? overlayRaster_->RasterizeCards(text,assets_) : overlayRaster_->Rasterize(text);
        overlayWasCards_=stageCards_;
        context_->UpdateSubresource(overlayTexture_.Get(), 0, nullptr, bits, overlayWidth * 4, 0);
        overlayText_.assign(text.data(), text.size());
    }
    DrawPanel(overlayView_.Get(), overlayHeight, modal ? static_cast<float>(overlayWidth) : 600.0f, modal);
}

void Renderer::DrawHud(const Stage& stage)
{
    if(viewport_.Width<=16 || viewport_.Height<=16) return;
    const auto& p=stage.GetPlayer();
    const auto& g=p.Progress();
    const unsigned kills=campaignHud_?hudKills_:stage.Kills();
    const unsigned seconds=(campaignHud_?hudTicks_:stage.ElapsedTicks())/120;
    const auto id=static_cast<unsigned>(stage.Layout().id);
    const auto mode = static_cast<unsigned>(characterMode_) | (static_cast<unsigned>(graphicsQuality_) << 8) | (floraSelected_ ? (1u << 16) : 0u);
    const wchar_t* qualityLabel = graphicsQuality_ == GraphicsQuality::Low ? L"낮음"
        : graphicsQuality_ == GraphicsQuality::High ? L"높음" : L"중간";
    std::wstring modeLabel = floraSelected_ ? L"2.5D" : characterMode_ == CharacterMode::Hd ? L"HD 2.5D"
        : characterMode_ == CharacterMode::Model ? L"3D" : L"2D";
    modeLabel += L" · ";
    modeLabel += qualityLabel;
    unsigned potions=0;
    for(const auto& item:stage.Items().inventory.Slots())
        if(item.id==ItemId::Potion || item.id==ItemId::GreaterPotion) potions+=item.quantity;
    const auto& boss=stage.GetBoss();
    const auto notice=stage.Notice();
    using Key=std::array<unsigned long long,10>;
    const Key keys[]{
        {static_cast<unsigned>(p.Hp().Value()),static_cast<unsigned>(p.Hp().Maximum()),static_cast<unsigned>(g.Level()),mode},
        {id,static_cast<unsigned>(stage.Area()),kills,seconds,static_cast<unsigned>(notice.result),static_cast<unsigned>(notice.item.id),stage.RecentLevelUp()},
        {static_cast<unsigned>(g.Experience()),static_cast<unsigned>(g.Needed()),stage.Items().gold,potions,
            static_cast<unsigned>((p.SweepCooldown()+11)/12),static_cast<unsigned>((p.BurstCooldown()+11)/12),
            static_cast<unsigned>(p.SweepCooldownTotal()),static_cast<unsigned>(p.BurstCooldownTotal()),
            p.State()==PlayerState::Dodge,p.State()==PlayerState::Attack},
        {id,static_cast<unsigned>(boss.Phase()),static_cast<unsigned>(boss.Hp().Value()),static_cast<unsigned>(boss.Hp().Maximum())}
    };
    const int count=stage.Area()==Region::Arena && boss.Hp().Alive()?4:3;
    if(!hudRaster_) hudRaster_=std::make_unique<OverlayRaster>(HudPanelHeight);
    for(int i=0;i<count;++i){
        auto& panel=hudPanels_[i];
        bool redraw=panel.key!=keys[i];
        if(!panel.texture){
            CreateOverlaySurface(HudPanelHeight,panel.texture,panel.view);
            redraw=true;
        }
        if(redraw){
            const auto* bits=hudRaster_->RasterizeHud(stage,i,kills,seconds,assets_,modeLabel.c_str(),floraSelected_);
            context_->UpdateSubresource(panel.texture.Get(),0,nullptr,bits,overlayWidth*4,0);
            panel.key=keys[i];
        }

    }
    BeginPanels(4);
    for(int i=0;i<count;++i)
        DrawPanelQuad(hudPanels_[i].view.Get(),HudRect(viewport_.Width,viewport_.Height,i));
    EndPanels(4);
    if (floraSelected_) {
        const auto panel = HudRect(viewport_.Width, viewport_.Height, 0);
        DrawFloraPortrait({panel.x + panel.width * 15 / PanelWidth,
            panel.y + panel.height * 15 / HudPanelHeight, panel.width * 101 / PanelWidth,
            panel.height * 98 / HudPanelHeight}, true);
    }
}

void Renderer::CreateOverlaySurface(UINT height, ComPtr<ID3D11Texture2D>& texture,
    ComPtr<ID3D11ShaderResourceView>& view)
{
    D3D11_TEXTURE2D_DESC ui{};
    ui.Width = overlayWidth;
    ui.Height = height;
    ui.MipLevels = ui.ArraySize = 1;
    ui.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    ui.SampleDesc.Count = 1;
    ui.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    Check(device_->CreateTexture2D(&ui, nullptr, &texture), "Create overlay texture");
    Check(device_->CreateShaderResourceView(texture.Get(), nullptr, &view), "Create overlay view");
}

void Renderer::DrawInventory(const Stage& stage, std::size_t selection, bool changed)
{
    if (!inventoryRaster_) {
        inventoryRaster_ = std::make_unique<OverlayRaster>(inventoryHeight);
        CreateOverlaySurface(inventoryHeight, inventoryTexture_, inventoryView_);
        changed = true;
    }
    if (changed) {
        const auto* bits = inventoryRaster_->RasterizeBag(stage, selection);
        context_->UpdateSubresource(inventoryTexture_.Get(), 0, nullptr, bits, overlayWidth * 4, 0);
    }
    if (viewport_.Width > 16.0f && viewport_.Height > 16.0f) {
        DrawPanel(inventoryView_.Get(), inventoryHeight, static_cast<float>(overlayWidth), true);
    }
}

void Renderer::DrawGrowth(const Stage& stage, std::wstring_view text, int selection)
{
    if (!growthRaster_) {
        growthRaster_ = std::make_unique<OverlayRaster>(GrowthHeight);
        CreateOverlaySurface(GrowthHeight, growthTexture_, growthView_);
    }
    if (selection != growthSelection_ || text != std::wstring_view(growthText_)) {
        const auto* bits = growthRaster_->Rasterize(text, &stage.GetPlayer().Progress(), selection);
        context_->UpdateSubresource(growthTexture_.Get(), 0, nullptr, bits, overlayWidth * 4, 0);
        growthText_.assign(text.data(), text.size());
        growthSelection_ = selection;
    }
    DrawPanel(growthView_.Get(), GrowthHeight, static_cast<float>(overlayWidth), true);
}

void Renderer::DrawPanel(ID3D11ShaderResourceView* view, UINT pixelsHigh, float maxWidth, bool modal, bool badge)
{
    const float uiScale = std::clamp(viewport_.Height / 900.0f, 1.0f, 1.45f);
    const auto rect = FitPanel(viewport_.Width, viewport_.Height, static_cast<float>(overlayWidth),
        static_cast<float>(pixelsHigh), maxWidth * uiScale, modal);
    if (rect.width == 0) return;
    const float age = std::chrono::duration<float>(std::chrono::steady_clock::now() - panelStarted_).count();
    const unsigned fade = modal ? static_cast<unsigned>(std::clamp(age * 30.f,0.f,4.f)) : 4;
    DrawPanelRect(view,{badge ? 8.0f : rect.x,rect.y,rect.width,rect.height},fade);
}

void Renderer::BeginPanels(unsigned fade)
{
    context_->OMSetRenderTargets(1, renderTarget_.GetAddressOf(), nullptr);
    context_->OMSetBlendState(overlayBlend_.Get(), nullptr, 0xffffffffu);
    context_->IASetInputLayout(nullptr);
    context_->VSSetShader(overlayVs_.Get(), nullptr, 0);
    context_->PSSetShader(overlayPs_.Get(), nullptr, 0);
    if (fade < panelFades_.size())
        context_->PSSetConstantBuffers(8, 1, panelFades_[fade].GetAddressOf());
    context_->PSSetSamplers(0, 1, overlaySampler_.GetAddressOf());
}

void Renderer::DrawPanelQuad(ID3D11ShaderResourceView* view, const PanelRect& rect)
{
    const D3D11_VIEWPORT ui{rect.x,rect.y,rect.width,rect.height,0.0f,1.0f};
    context_->RSSetViewports(1, &ui);
    context_->PSSetShaderResources(0, 1, &view);
    context_->Draw(3, 0);
}

void Renderer::EndPanels(unsigned fade)
{
    ID3D11ShaderResourceView* none = nullptr;
    context_->PSSetShaderResources(0, 1, &none);
    if (fade < panelFades_.size()) {
        ID3D11Buffer* clear = nullptr;
        context_->PSSetConstantBuffers(8, 1, &clear);
    }
    context_->IASetInputLayout(inputLayout_.Get());
    context_->RSSetViewports(1, &viewport_);
}

void Renderer::DrawPanelRect(ID3D11ShaderResourceView* view, const PanelRect& rect, unsigned fade)
{
    BeginPanels(fade);
    DrawPanelQuad(view, rect);
    EndPanels(fade);
}

PresentResult Renderer::EndFrame()
{
#ifdef ECLIPSE_VERIFY_STAGE
    if (!swapChain_) return PresentResult::Submitted;
#endif
    const HRESULT result = swapChain_->Present(1, 0);
    Check(result, "Present");
    if (result == S_OK) {
        return PresentResult::Submitted;
    }
    return result == DXGI_STATUS_OCCLUDED ? PresentResult::Occluded : PresentResult::Other;
}

PresentResult Renderer::Draw(const Camera& camera, float rotation)
{
    const auto eye = XMVectorSet(std::sin(camera.yaw) * camera.distance,
        0.38f * camera.distance, -std::cos(camera.yaw) * camera.distance, 1.0f);
    const auto view = XMMatrixLookAtLH(eye, XMVectorZero(), XMVectorSet(0, 1, 0, 0));
    const auto projection = XMMatrixPerspectiveFovLH(XM_PIDIV4,
        viewport_.Width / viewport_.Height, 0.1f, 50.0f);
    XMFLOAT4X4 matrix;
    XMStoreFloat4x4(&matrix, XMMatrixRotationY(rotation) * view * projection);

    BeginFrame();
    const UINT stride = sizeof(Vertex), offset = 0;
    context_->IASetVertexBuffers(0, 1, vertices_.GetAddressOf(), &stride, &offset);
    context_->IASetIndexBuffer(indices_.Get(), DXGI_FORMAT_R16_UINT, 0);
    context_->VSSetShader(vertexShader_.Get(), nullptr, 0);
    context_->UpdateSubresource(constants_.Get(), 0, nullptr, &matrix, 0, 0);
    context_->DrawIndexed(static_cast<UINT>(cubeIndices.size()), 0, 0);
    return EndFrame();
}

PresentResult Renderer::Draw(const Stage& stage, std::wstring_view overlay, bool modal,
    float terminalSeconds, bool title, int inventorySelection, bool inventoryChanged, int growthSelection)
{
    const int kind = inventorySelection >= 0 ? 3 : growthSelection >= 0 ? 4 : title ? (stageCards_?5:2) : modal ? 1 : 0;
    if (kind != panelKind_) {
        panelKind_ = kind;
        panelStarted_ = std::chrono::steady_clock::now();
    }
    const float aspect = viewport_.Width / viewport_.Height;
    constexpr const wchar_t* directories[]{L"ruins_processed",L"forest_processed",L"castle_processed"};
    const auto index = static_cast<std::size_t>(stage.Layout().id);
    auto& landscape = landscapes_[index];
    if (!triedLandscape_[index]) {
        triedLandscape_[index] = true;
        if (!assets_.empty()) landscape.Load(device_.Get(),assets_ / directories[index]);
    }
    const bool flora = title && floraPicker_ ? floraPreview_ : floraSelected_;
    LHighlightOverride lHighlight{};
    if (!title && stage.Area() == Region::Training) lHighlight = practiceLHighlight_.Update(stage);
    else practiceLHighlight_.Reset();
#ifdef ECLIPSE_VERIFY_STAGE
    testLHighlightAge_ = lHighlight.active ? lHighlight.age : 0.0f;
    testLHighlightTime_ = lHighlight.active ? lHighlight.time : 0.0f;
#endif
    const auto* lHighlightOverride = lHighlight.active ? &lHighlight : nullptr;
    // Flora uses its own pastel garden art instead of the campaign landscape.
    const bool landscapeReady = landscape.Ready() && !flora;
    const bool model = !flora && characterMode_ == CharacterMode::Model;
    const bool sprite = characterMode_ == CharacterMode::Hd ? playerHd_.Ready() : playerSprite_.Ready();
    const bool externalPlayer = flora || model || sprite;
    unsigned enemyMask=0;
    if(enemySprites_.Ready()) {
        for(unsigned i=0;i<stage.Monsters().size();++i)
            if(stage.MonsterActive(i) && EnemyAnimation::Supported(stage.Monsters()[i].Kind())) enemyMask|=1u<<i;
    }
    const bool guardianScene = stage.Layout().id==StageId::Ruins &&
        (stage.Area()==Region::Arena || stage.Area()==Region::Cleared);
    if (guardianScene && !triedGuardian_) {
        triedGuardian_=true;
        if(!assets_.empty()) guardian_.Load(device_.Get(),assets_/L"boss_processed"/L"royal_guardian");
    }
    bool bossSprite=guardianScene && guardian_.Ready();
    const auto effectQuality = static_cast<unsigned>(graphicsQuality_);
    const auto playerEffects = flora ? PlayerEffects::Flora : PlayerEffects::Knight;
    auto art = ComposeStageArt(stage, aspect, terminalSeconds, title, externalPlayer, false, landscapeReady,
        enemyMask,bossSprite,false,effectQuality,playerEffects,lHighlightOverride);
    if (bossSprite && !guardian_.Prepare(context_.Get(),stage,art,terminalSeconds)) {
        bossSprite=false;
        art=ComposeStageArt(stage,aspect,terminalSeconds,title,externalPlayer,false,landscapeReady,
            enemyMask,false,false,effectQuality,playerEffects,lHighlightOverride);
    }
    if (enemyMask && !enemySprites_.Prepare(context_.Get(),stage.Monsters().data(),stage.Monsters().size(),
        art,stage.ElapsedTicks(),terminalSeconds,stage.Area()==Region::Cleared,enemyMask)) {
        enemyMask=0;
        art=ComposeStageArt(stage,aspect,terminalSeconds,title,externalPlayer,false,landscapeReady,
            0,bossSprite,false,effectQuality,playerEffects,lHighlightOverride);
    }
    BeginFrame(art.sky.data(),model && graphicsQuality_ != GraphicsQuality::Low);
    std::optional<ForestScene> scene;
    bool showLandscape = false;
    if (landscapeReady) {
        scene = ComposeLandscape(stage, art, landscape.Images(), forestQuality_, !model);
        showLandscape = DrawLandscape(landscape, art, scene->world);
        if (!showLandscape) art = ComposeStageArt(stage, aspect, terminalSeconds, title, externalPlayer,false,false,
            enemyMask,bossSprite,false,effectQuality,playerEffects,lHighlightOverride);
        auto* target=SceneTarget();
        context_->OMSetRenderTargets(1, &target, SceneDepth());
        context_->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
        context_->PSSetShader(pixelShader_.Get(), nullptr, 0);
        context_->IASetInputLayout(inputLayout_.Get());
    }
    const float sx = 1.0f / art.halfWidth, sy = 2.0f / art.span;
    if (!context_ || !instances_ || !stageVertices_ || !stageIndices_)
        throw std::runtime_error("Stage instance rendering resources are unavailable");
    const auto instanceCount = art.BoundedCount();
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Check(context_->Map(instances_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Map stage instance buffer");
    if (!mapped.pData) {
        context_->Unmap(instances_.Get(), 0);
        throw std::runtime_error("Mapped stage instance buffer has no data");
    }
    auto* destination = static_cast<unsigned char*>(mapped.pData);
    std::size_t opaqueCount = 0, effectCount = 0, sparkleCount = 0;
    const auto effectShape = [](ArtShape shape) { return shape >= ArtShape::MagicSigil; };
    const auto sparkleShape = [](ArtShape shape) {
        return shape == ArtShape::StarSpark || shape == ArtShape::CharacterSparkleGlow;
    };
    for (std::size_t i = 0; i < instanceCount; ++i) {
        if (effectShape(art.boxes[i].shape)) continue;
        const auto instance = ProjectBox(art.boxes[i], art.cameraX, art.cameraY, sx, sy);
        std::memcpy(destination + opaqueCount++ * sizeof(instance), &instance, sizeof(instance));
    }
    for (std::size_t i = 0; i < instanceCount; ++i) {
        if (!effectShape(art.boxes[i].shape) || sparkleShape(art.boxes[i].shape)) continue;
        const auto instance = ProjectBox(art.boxes[i], art.cameraX, art.cameraY, sx, sy);
        std::memcpy(destination + (opaqueCount + effectCount++) * sizeof(instance), &instance, sizeof(instance));
    }
    for (std::size_t i = 0; i < instanceCount; ++i) {
        if (!sparkleShape(art.boxes[i].shape)) continue;
        const auto instance = ProjectBox(art.boxes[i], art.cameraX, art.cameraY, sx, sy);
        std::memcpy(destination + (opaqueCount + effectCount + sparkleCount++) * sizeof(instance), &instance, sizeof(instance));
    }
    context_->Unmap(instances_.Get(), 0);
    const UINT stride = sizeof(Vertex), offset = 0;
    context_->IASetVertexBuffers(0, 1, stageVertices_.GetAddressOf(), &stride, &offset);
    context_->IASetIndexBuffer(stageIndices_.Get(), DXGI_FORMAT_R16_UINT, 0);
    context_->VSSetShader(stageShader_.Get(), nullptr, 0);
    context_->DrawIndexedInstanced(static_cast<UINT>(stageIndices.size()), static_cast<UINT>(opaqueCount), 0, 0, 0);
    if (effectCount) {
        auto* target = SceneTarget();
        context_->OMSetRenderTargets(1, &target, SceneDepth());
        context_->OMSetBlendState(overlayBlend_.Get(), nullptr, 0xffffffffu);
        context_->OMSetDepthStencilState(spriteDepth_.Get(), 0);
        context_->DrawIndexedInstanced(static_cast<UINT>(stageIndices.size()), static_cast<UINT>(effectCount),
            0, 0, static_cast<UINT>(opaqueCount));
        context_->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
        context_->OMSetDepthStencilState(nullptr, 0);
    }
    if(enemyMask || bossSprite) {
        context_->OMSetBlendState(spriteBlend_.Get(),nullptr,0xffffffffu);
        context_->OMSetDepthStencilState(spriteDepth_.Get(),0);
        context_->IASetInputLayout(nullptr);
        context_->VSSetShader(enemyVs_.Get(),nullptr,0);
        context_->PSSetShader(forestPs_.Get(),nullptr,0);
        context_->PSSetSamplers(0,1,overlaySampler_.GetAddressOf());
        if(enemyMask) enemySprites_.Draw(context_.Get());
        if(bossSprite) {
            context_->PSSetShader(guardianPs_.Get(),nullptr,0);
            guardian_.Draw(context_.Get());
        }
        context_->OMSetBlendState(nullptr,nullptr,0xffffffffu);
        context_->OMSetDepthStencilState(nullptr,0);
        context_->IASetInputLayout(inputLayout_.Get());
    }
    if (!title && !flora) DrawMagic(stage, art);
    if (flora) DrawFlora(stage, art, title, terminalSeconds, lHighlightOverride);
    else if (model) {
        const auto& player = stage.GetPlayer();
        const auto& swing = player.Swing();
        const auto motion = Character3D::SelectMotion(player.State(),swing.Current(),stage.PoseTicks(),
            stage.LandingTicks(),swing.Age(),swing.Data(),stage.ElapsedTicks(),
            player.State()==PlayerState::Dead ? terminalSeconds : 0.0f,title,
            static_cast<unsigned>(stage.Layout().id)*8 + static_cast<unsigned>(stage.Area())*2 + static_cast<unsigned>(title));
        Character3D::SceneLighting light;
        if (stage.Layout().id == StageId::Forest)
            light={{.82f,.98f,.91f},{1.0f,.96f,.82f}};
        else if (stage.Layout().id == StageId::Citadel)
            light={{.93f,.85f,.99f},{1.0f,.88f,.72f}};
        float bestGap=1.8f;
        for (const auto& platform : stage.Layout().surfaces) {
            const float gap=player.Y()-platform.top;
            if (player.X()<platform.left || player.X()>platform.right || gap<-.015f || gap>=bestGap) continue;
            bestGap=gap;
            light.shadowX=player.X();
            light.shadowY=platform.top-.025f;
            light.shadowWidth=std::min({.40f+.14f*gap,player.X()-platform.left,platform.right-player.X()});
            light.shadowStrength=.44f*(1-std::clamp(gap/1.8f,0.0f,1.0f));
        }
        character_.Draw(context_.Get(), player.X(), player.Y(), player.Facing(),
            art.cameraX, art.cameraY, art.halfWidth, art.span,motion,light);
    } else if (sprite) DrawPlayer(stage, art, terminalSeconds, title);
    if (showLandscape) DrawLandscape(landscape, art, scene->foreground);
    // Character sparkles are intentionally the final world-space effect pass so the
    // player mesh and foreground foliage cannot depth-occlude the small glints.
    if (sparkleCount) {
        auto* target = SceneTarget();
        context_->OMSetRenderTargets(1, &target, nullptr);
        context_->OMSetBlendState(overlayBlend_.Get(), nullptr, 0xffffffffu);
        context_->IASetInputLayout(inputLayout_.Get());
        context_->IASetVertexBuffers(0, 1, stageVertices_.GetAddressOf(), &stride, &offset);
        context_->IASetIndexBuffer(stageIndices_.Get(), DXGI_FORMAT_R16_UINT, 0);
        context_->VSSetShader(stageShader_.Get(), nullptr, 0);
        context_->PSSetShader(pixelShader_.Get(), nullptr, 0);
        context_->VSSetConstantBuffers(1, 1, instances_.GetAddressOf());
        context_->DrawIndexedInstanced(static_cast<UINT>(stageIndices.size()), static_cast<UINT>(sparkleCount),
            0, 0, static_cast<UINT>(opaqueCount + effectCount));
        context_->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    }
    if (title && floraPicker_ && floraPreview_) {
        const float width = (std::min)(viewport_.Width * .35f, viewport_.Height * .50f);
        const float height = width * 339.0f / 508;
        DrawFloraPortrait({viewport_.Width * .72f - width * .5f, viewport_.Height * .22f, width, height});
    }
    ResolveScene();
    if (inventorySelection >= 0) DrawInventory(stage, static_cast<std::size_t>(inventorySelection), inventoryChanged);
    else if (growthSelection >= 0) DrawGrowth(stage, overlay, growthSelection);
    else if (modal || debugHud_) DrawOverlay(overlay, modal && !(title && floraPicker_));
    else if (!title) DrawHud(stage);
    if (!flora && !title && (debugHud_ || characterMode_==CharacterMode::Unavailable)) DrawCharacterMode();
    return EndFrame();
}

bool Renderer::DrawLandscape(const ForestTextures& texture, const StageArt& art, const ForestBatch& batch)
{
    if (batch.count == 0) return true;
    auto* target=SceneTarget();
    context_->OMSetRenderTargets(1, &target, nullptr);
    context_->OMSetBlendState(spriteBlend_.Get(), nullptr, 0xffffffffu);
    context_->IASetInputLayout(nullptr);
    context_->VSSetShader(forestVs_.Get(), nullptr, 0);
    context_->PSSetShader(forestPs_.Get(), nullptr, 0);
    context_->PSSetSamplers(0, 1, overlaySampler_.GetAddressOf());
    const bool drawn = texture.Draw(context_.Get(), art, batch);
    context_->IASetInputLayout(inputLayout_.Get());
    return drawn;
}

void Renderer::DrawPlayer(const Stage& stage, const StageArt& art, float terminalSeconds, bool title)
{
    const bool hd = characterMode_ == CharacterMode::Hd;
    const auto& sprite = hd ? playerHd_ : playerSprite_;
    const auto& player = stage.GetPlayer();
    const auto& swing = player.Swing();
    const auto elapsed = player.State() == PlayerState::Dead ? static_cast<unsigned>(terminalSeconds / Stage::Step) : 0u;
    const PlayerPose pose{player.State(), swing.Current(), stage.PoseTicks() + elapsed, stage.LandingTicks(),
        swing.Age(), swing.Data()};
    auto frame = title ? 0 : hd ? PlayerHdFrame(pose) : PlayerFrame(pose);
#ifdef ECLIPSE_VERIFY_STAGE
    if (hd && testPlayerFrame_ < PlayerFrameCount) frame = testPlayerFrame_;
#endif
    const float sx = 1.0f / art.halfWidth, sy = 2.0f / art.span;
    float hdDisplayScale = HdCharacterDisplayScale;
#ifdef ECLIPSE_VERIFY_STAGE
    if (hd) hdDisplayScale = testPlayerScale_;
#endif
    const auto quad = sprite.Quad(frame, player.X() - art.cameraX,
        player.Y() - art.cameraY, player.Facing(), sx, sy, hd ? hdDisplayScale : 1.0f);
    context_->OMSetBlendState(spriteBlend_.Get(), nullptr, 0xffffffffu);
    context_->OMSetDepthStencilState(spriteDepth_.Get(), 0);
    context_->IASetInputLayout(nullptr);
    context_->VSSetShader(spriteVs_.Get(), nullptr, 0);
    context_->PSSetShader(hd ? playerHdPs_.Get() : overlayPs_.Get(), nullptr, 0);
    context_->PSSetSamplers(0, 1, overlaySampler_.GetAddressOf());
    if (hd) {
        context_->PSSetConstantBuffers(9, 1, playerHdLight_.GetAddressOf());
        float bestGap = 1.35f, floor = 0.0f, radius = 0.0f;
        for (const auto& platform : stage.Layout().surfaces) {
            const float gap = player.Y() - platform.top;
            if (player.X() <= platform.left || player.X() >= platform.right || gap < -.015f || gap >= bestGap) continue;
            bestGap = gap;
            floor = platform.top;
            radius = (std::min)({.42f + .13f * gap, player.X() - platform.left, platform.right - player.X()});
        }
        if (radius > .02f) {
            const std::array<float, 4> shadow{0, 0, 0, .44f * (1 - bestGap / 1.35f)};
            context_->UpdateSubresource(playerHdLight_.Get(), 0, nullptr, shadow.data(), 0, 0);
            sprite.Draw(context_.Get(), {{{(player.X() - art.cameraX - radius) * sx,
                (floor - art.cameraY + .027f) * sy, 2 * radius * sx, .15f * sy}}, {{0, 0, 1, 1}}});
        }
        constexpr std::array<std::array<float, 4>, 3> lighting{{
            {1.08f, 1.02f, .96f, 0}, {.95f, 1.06f, .96f, 0}, {1.04f, .98f, 1.07f, 0}}};
        auto sceneLight = lighting[static_cast<std::size_t>(stage.Layout().id)];
        if (graphicsQuality_ == GraphicsQuality::High) sceneLight[3] = -1.0f;
        context_->UpdateSubresource(playerHdLight_.Get(), 0, nullptr, sceneLight.data(), 0, 0);
    }
    sprite.Draw(context_.Get(), quad);
    if (hd) {
        ID3D11Buffer* none = nullptr;
        context_->PSSetConstantBuffers(9, 1, &none);
    }
    context_->IASetInputLayout(inputLayout_.Get());
    context_->OMSetDepthStencilState(nullptr, 0);
}

void Renderer::LoadPlayerSprites()
{
    playerSprite_.Load(device_.Get(), assets_ / L"player_processed");
    if (playerHd_.Load(device_.Get(), assets_ / L"player_hd_v226_processed")) characterMode_ = CharacterMode::Hd;
}

void Renderer::ToggleCharacterMode()
{
    if (floraSelected_) return;
    if (characterMode_ == CharacterMode::Model) {
        characterMode_ = CharacterMode::Sprite;
    } else if (playerHd_.Ready() &&
        (characterMode_ == CharacterMode::Sprite || characterMode_ == CharacterMode::Unavailable)) {
        characterMode_ = CharacterMode::Hd;
    } else {
        characterError_ = Character3D::LoadError::Missing;
        bool ready = character_.Ready();
        if (!ready && !assets_.empty()) {
            const auto directory = assets_ / L"player_3d";
            ready = character_.Load(device_.Get(),directory / L"phase176" / L"player_phase176.glb",
                &characterError_,Character3D::CharacterProfile::VroidCostume);
            if (!ready) ready = character_.Load(device_.Get(),directory / L"phase174" / L"player_phase174.glb",&characterError_);
            if (!ready) ready = character_.Load(device_.Get(),directory / L"phase13" / L"player_phase13.glb",&characterError_);
            if (!ready) ready=character_.Load(device_.Get(),directory / L"v9" / L"player_v9.glb",&characterError_);
        }
        characterMode_ = ready ? CharacterMode::Model : CharacterMode::Unavailable;
    }
}

void Renderer::CycleGraphicsQuality() noexcept
{
    switch (graphicsQuality_) {
    case GraphicsQuality::Low:
        graphicsQuality_ = GraphicsQuality::Medium;
        forestQuality_ = ForestQuality::Full;
        break;
    case GraphicsQuality::Medium:
        graphicsQuality_ = GraphicsQuality::High;
        forestQuality_ = ForestQuality::Full;
        break;
    case GraphicsQuality::High:
        graphicsQuality_ = GraphicsQuality::Low;
        forestQuality_ = ForestQuality::Reduced;
        break;
    }
}

void Renderer::DrawCharacterMode()
{
    const bool failed = characterMode_ == CharacterMode::Unavailable;
    std::wstring text = characterMode_ == CharacterMode::Model ? (character_.Animated() ? L"4 / F4   3D 애니메이션" : L"4 / F4   3D 정적 메시")
        : characterMode_ == CharacterMode::Hd ? L"4 / F4   HD 2.5D" : L"4 / F4   2D 스프라이트";
    if (failed) {
        using Character3D::LoadError;
        const wchar_t* reason = L"알 수 없는 오류";
        switch (characterError_) {
        case LoadError::Missing: reason = L"GLB 파일 없음"; break;
        case LoadError::Read: reason = L"GLB 파일 읽기 실패"; break;
        case LoadError::FileSize: reason = L"GLB 파일 크기 범위 초과"; break;
        case LoadError::InvalidGlb: reason = L"GLB 헤더 또는 청크 오류"; break;
        case LoadError::Json: reason = L"GLB JSON 오류"; break;
        case LoadError::Geometry: reason = L"모델 데이터 손상 또는 형식 미지원"; break;
        case LoadError::Texture: reason = L"내장 텍스처 처리 실패"; break;
        case LoadError::Graphics: reason = L"DirectX 리소스 초기화 실패"; break;
        case LoadError::Memory: reason = L"메모리 부족"; break;
        case LoadError::None: break;
        }
        text += L"\n3D 로드 실패 · ";
        text += reason;
    }
    if (text != badgeText_) {
        if (!badgeTexture_) CreateOverlaySurface(overlayHeight, badgeTexture_, badgeView_);
        if (!overlayRaster_) overlayRaster_ = std::make_unique<OverlayRaster>();
        const auto* bits = overlayRaster_->Rasterize(text);
        context_->UpdateSubresource(badgeTexture_.Get(),0,nullptr,bits,overlayWidth*4,0);
        badgeText_ = text;
    }
    DrawPanel(badgeView_.Get(),overlayHeight,failed ? 360.0f : 240.0f,false,true);
}









