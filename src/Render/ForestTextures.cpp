#include "ForestTextures.h"

#include <cstring>
#include <fstream>

using Microsoft::WRL::ComPtr;

namespace {
constexpr std::size_t HeaderSize = 12, RegionSize = 8;
struct Instance {
    std::array<float, 4> rect, uv, color;
};
static_assert(sizeof(Instance) == 48);
int Read16(const unsigned char* p) noexcept { return p[0] | (p[1] << 8); }
}

bool ForestTextures::Load(ID3D11Device* device, const std::filesystem::path& directory) noexcept
{
    if (Ready()) return true;
    if (!device || directory.empty()) return false;
    try {
        std::array<unsigned char, HeaderSize + ForestPartCount * RegionSize> bytes{};
        std::ifstream stream(directory / L"forest_atlas.bin", std::ios::binary);
        if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())) ||
            stream.peek() != std::char_traits<char>::eof() || std::memcmp(bytes.data(), "EFL1", 4) ||
            Read16(bytes.data() + 8) != static_cast<int>(ForestPartCount)) return false;
        const int width = Read16(bytes.data() + 4), height = Read16(bytes.data() + 6);
        if (width < 16 || height < 16 || width > 4096 || height > 4096) return false;
        ForestImages images{};
        for (std::size_t i = 0; i < images.size(); ++i) {
            const auto* record = bytes.data() + HeaderSize + i * RegionSize;
            auto& image = images[i];
            image = {Read16(record), Read16(record + 2), Read16(record + 4), Read16(record + 6)};
            if (image.x < 2 || image.y < 2 || image.width < 2 || image.height < 2 ||
                image.x + image.width > width - 2 || image.y + image.height > height - 2) return false;
            for (std::size_t j = 0; j < i; ++j) {
                const auto& other = images[j];
                if (image.x < other.x + other.width && other.x < image.x + image.width &&
                    image.y < other.y + other.height && other.y < image.y + image.height) return false;
            }
        }
        if (images[static_cast<std::size_t>(ForestPart::Ground)].width <
            images[static_cast<std::size_t>(ForestPart::Ground)].height) return false;
        ComPtr<ID3D11ShaderResourceView> view;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Instance) * ForestBatchCapacity;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (!LoadPngTexture(device, directory / L"forest_atlas.png", width, height, view) ||
            FAILED(device->CreateBuffer(&desc, nullptr, &constants_))) return false;
        width_ = width;
        height_ = height;
        images_ = images;
        view_ = view;
        return true;
    } catch (...) {
        return false;
    }
}

bool ForestTextures::Draw(ID3D11DeviceContext* context, const StageArt& art, const ForestBatch& batch) const noexcept
{
    if (batch.count == 0) return true;
    if (!context || !Ready() || batch.count > ForestBatchCapacity || batch.overflow ||
        !std::isfinite(art.cameraX) || !std::isfinite(art.cameraY) ||
        !std::isfinite(art.halfWidth) || !std::isfinite(art.span) || art.halfWidth <= 0 || art.span <= 0) return false;
    for (std::size_t i = 0; i < batch.count; ++i) {
        const auto& q = batch.quads[i];
        if (static_cast<std::size_t>(q.part) >= images_.size() ||
            !std::isfinite(q.left) || !std::isfinite(q.top) ||
            !std::isfinite(q.width) || !std::isfinite(q.height) || q.width <= 0 || q.height <= 0 ||
            !(q.opacity >= 0 && q.opacity <= 1) || !(q.u0 >= 0 && q.u0 <= 1) ||
            !(q.u1 >= 0 && q.u1 <= 1)) return false;
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context->Map(constants_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
    auto* destination = static_cast<unsigned char*>(mapped.pData);
    const float sx = 1.0f / art.halfWidth, sy = 2.0f / art.span;
    const float tx = 1.0f / width_, ty = 1.0f / height_;
    for (std::size_t i = 0; i < batch.count; ++i) {
        const auto& q = batch.quads[i];
        const auto& image = images_[static_cast<std::size_t>(q.part)];
        const Instance data{
            {(q.left - art.cameraX) * sx, (q.top - art.cameraY) * sy, q.width * sx, q.height * sy},
            {(image.x + image.width * q.u0) * tx, image.y * ty, image.width * (q.u1 - q.u0) * tx, image.height * ty},
            {q.opacity, q.opacity, q.opacity, q.opacity}};
        std::memcpy(destination + i * sizeof(data), &data, sizeof(data));
    }
    context->Unmap(constants_.Get(), 0);
    context->VSSetConstantBuffers(3, 1, constants_.GetAddressOf());
    context->PSSetShaderResources(0, 1, view_.GetAddressOf());
    context->DrawInstanced(6, static_cast<UINT>(batch.count), 0, 0);
    ID3D11ShaderResourceView* none = nullptr;
    context->PSSetShaderResources(0, 1, &none);
    return true;
}
