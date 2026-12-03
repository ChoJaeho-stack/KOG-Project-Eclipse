#include "CampaignSave.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace {
constexpr std::array<std::uint8_t, 5> header{'E', 'C', 'L', 'S', 1};
constexpr DWORD maxFileSize = 8192;
using Bytes = std::vector<std::uint8_t>;

void Put(Bytes& bytes, std::uint64_t number, unsigned width = 4)
{
    for (unsigned i = 0; i < width; ++i) bytes.push_back(static_cast<std::uint8_t>(number >> (8 * i)));
}

void PutFloat(Bytes& bytes, float value)
{
    std::uint32_t bits;
    static_assert(sizeof(bits) == sizeof(value));
    std::memcpy(&bits, &value, sizeof(bits));
    Put(bytes, bits);
}

class Reader {
public:
    Reader(const Bytes& bytes, std::size_t begin, std::size_t end) : bytes_(bytes), pos_(begin), end_(end) {}

    std::uint64_t Get(unsigned width)
    {
        if (width > end_ - pos_) {
            valid_ = false;
            return 0;
        }
        std::uint64_t result = 0;
        for (unsigned i = 0; i < width; ++i) result |= static_cast<std::uint64_t>(bytes_[pos_++]) << (8 * i);
        return result;
    }
    unsigned Number() { return static_cast<unsigned>(Get(4)); }
    unsigned Small(unsigned limit)
    {
        const auto value = static_cast<unsigned>(Get(1));
        if (value > limit) valid_ = false;
        return value;
    }
    ItemId Item() { return static_cast<ItemId>(Small(static_cast<unsigned>(itemCatalog.size() - 1))); }
    float Float()
    {
        const std::uint32_t bits = Number();
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    bool Done() const { return valid_ && pos_ == end_; }

private:
    const Bytes& bytes_;
    std::size_t pos_, end_;
    bool valid_ = true;
};

std::uint32_t Checksum(const Bytes& bytes, std::size_t size)
{
    std::uint32_t hash = 2166136261u;
    for (std::size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

bool ValidDrops(const CampaignState& state)
{
    for (std::size_t i = 0; i < state.checkpoints.size(); ++i) {
        const auto& ground = stageDefinitions[i].surfaces.front();
        for (const auto& drop : state.checkpoints[i].drops) {
            if (drop.item.Empty()) {
                if (drop.item.quantity != 0 || drop.bossReward || drop.x != 0 || drop.y != 0) return false;
                continue;
            }
            if (!state.Unlocked(i) || !std::isfinite(drop.x) || !std::isfinite(drop.y) ||
                drop.x < ground.left - 2 || drop.x > ground.right + 2 || drop.y < 0 || drop.y > 10 ||
                (drop.bossReward && !state.Cleared(i))) return false;
            if (drop.item.id == ItemId::Gold) {
                if (drop.item.quantity == 0 || drop.item.quantity > 90) return false;
            } else if (!ValidItemStack(drop.item)) {
                return false;
            }
        }
    }
    return true;
}

void PutItem(Bytes& bytes, ItemStack item)
{
    Put(bytes, static_cast<unsigned>(item.id), 1);
    Put(bytes, item.quantity);
}

Bytes Encode(const CampaignState& state)
{
    Bytes bytes(header.begin(), header.end());
    Put(bytes, state.stage, 1);
    Put(bytes, state.cleared, 1);
    Put(bytes, state.atClear, 1);
    Put(bytes, state.ticks);
    Put(bytes, state.items.gold, 8);
    Put(bytes, state.growth.Level(), 1);
    Put(bytes, state.growth.Experience());
    Put(bytes, state.growth.Points(), 1);
    for (auto skill : {Skill::Combo, Skill::Sweep, Skill::Burst}) Put(bytes, state.growth.Rank(skill), 1);
    for (const auto item : state.items.inventory.Slots()) PutItem(bytes, item);
    for (const auto id : state.items.equipment.Slots()) Put(bytes, static_cast<unsigned>(id), 1);
    for (const auto& checkpoint : state.checkpoints) {
        Put(bytes, checkpoint.rewards, 1);
        for (const auto& drop : checkpoint.drops) {
            PutItem(bytes, drop.item);
            PutFloat(bytes, drop.x);
            PutFloat(bytes, drop.y);
            Put(bytes, drop.bossReward, 1);
        }
    }
    Put(bytes, Checksum(bytes, bytes.size()));
    return bytes;
}

bool Decode(const Bytes& bytes, CampaignState& state)
{
    if (bytes.size() < header.size() + 4 || !std::equal(header.begin(), header.end(), bytes.begin())) return false;
    const auto end = bytes.size() - 4;
    Reader checksum(bytes, end, bytes.size());
    if (checksum.Number() != Checksum(bytes, end)) return false;
    Reader read(bytes, header.size(), end);
    CampaignState next;
    next.stage = read.Small(static_cast<unsigned>(stageDefinitions.size() - 1));
    next.cleared = read.Small(7);
    next.atClear = read.Small(1) != 0;
    next.ticks = read.Number();
    next.items.gold = read.Get(8);
    const auto level = read.Small(Growth::MaxLevel);
    const auto xp = read.Number();
    const auto points = read.Small(Growth::MaxLevel - 1);
    std::array<int, 3> ranks{};
    for (auto& rank : ranks) rank = static_cast<int>(read.Small(Growth::MaxRank));
    if (xp > 1000 || !next.growth.Restore(static_cast<int>(level), static_cast<int>(xp), static_cast<int>(points), ranks)) {
        return false;
    }
    std::array<ItemStack, Inventory::Capacity> bag{};
    for (auto& item : bag) item = {read.Item(), read.Number()};
    std::array<ItemId, Equipment::Capacity> equipment{};
    for (auto& id : equipment) id = read.Item();
    if (!next.items.inventory.Restore(bag) || !next.items.equipment.Restore(equipment)) return false;
    for (auto& checkpoint : next.checkpoints) {
        checkpoint.rewards = read.Small(Stage::AllRewards);
        for (auto& drop : checkpoint.drops) {
            drop.item = {read.Item(), read.Number()};
            drop.x = read.Float();
            drop.y = read.Float();
            drop.bossReward = read.Small(1) != 0;
        }
    }
    if (!read.Done() || !next.ValidProgress() || !ValidDrops(next)) return false;
    state = next;
    return true;
}
}

SaveResult ReadCampaignSave(const std::filesystem::path& path, CampaignState& state)
{
    if (path.empty()) return SaveResult::Error;
    const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? SaveResult::Missing : SaveResult::Error;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size)) {
        CloseHandle(file);
        return SaveResult::Error;
    }
    if (size.QuadPart <= 0 || size.QuadPart > maxFileSize) {
        CloseHandle(file);
        return SaveResult::Corrupt;
    }
    std::array<std::uint8_t, maxFileSize> buffer{};
    const auto length = static_cast<DWORD>(size.QuadPart);
    DWORD read = 0;
    const bool loaded = ReadFile(file, buffer.data(), length, &read, nullptr) && read == length;
    CloseHandle(file);
    if (!loaded) return SaveResult::Error;
    return Decode(Bytes(buffer.begin(), buffer.begin() + length), state) ? SaveResult::Ok : SaveResult::Corrupt;
}

SaveResult WriteCampaignSave(const std::filesystem::path& path, const CampaignState& state)
{
    if (path.empty() || !state.ValidProgress() || !ValidDrops(state)) return SaveResult::Error;
    const auto bytes = Encode(state);
    std::error_code error;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), error);
    if (error) return SaveResult::Error;
    static std::atomic<unsigned> sequence{0};
    auto temporary = path;
    temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64()) +
        L"." + std::to_wstring(sequence++) + L".tmp";
    const auto file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return SaveResult::Error;
    const auto length = static_cast<DWORD>(bytes.size());
    DWORD written = 0;
    const bool flushed = WriteFile(file, bytes.data(), length, &written, nullptr) &&
        written == length && FlushFileBuffers(file);
    const bool closed = CloseHandle(file) != FALSE;
    if (flushed && closed && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return SaveResult::Ok;
    }
    DeleteFileW(temporary.c_str());
    return SaveResult::Error;
}
