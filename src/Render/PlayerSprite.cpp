#include "PlayerSprite.h"

#include "PngTexture.h"
#include <cstdlib>
#include <cmath>
#include <fstream>

using Microsoft::WRL::ComPtr;

namespace {
constexpr int headerBytes = 16, frameBytes = 12, textureLimit = 4096;
using Metadata = std::array<unsigned char, headerBytes + PlayerFrameCount * frameBytes>;

int Unsigned16(const unsigned char* p) noexcept { return p[0] | (p[1] << 8); }
int Signed16(const unsigned char* p) noexcept
{
    const int value = Unsigned16(p);
    return value >= 32768 ? value - 65536 : value;
}
}

bool PlayerSprite::Load(ID3D11Device* device, const std::filesystem::path& directory) noexcept
{
    if (Ready()) return true;
    if (!device || directory.empty()) return false;
    try {
        Metadata metadata{};
        std::ifstream file(directory / L"player_atlas.bin", std::ios::binary);
        if (!file.read(reinterpret_cast<char*>(metadata.data()), static_cast<std::streamsize>(metadata.size())) ||
            file.peek() != std::char_traits<char>::eof()) return false;
        if (metadata[0] != 'E' || metadata[1] != 'A' || metadata[2] != 'P' || metadata[3] != '1' ||
            Unsigned16(metadata.data() + 8) != static_cast<int>(PlayerFrameCount)) return false;
        width_ = Unsigned16(metadata.data() + 4);
        height_ = Unsigned16(metadata.data() + 6);
        pixelsPerUnit_ = Unsigned16(metadata.data() + 10);
        if (width_ <= 0 || height_ <= 0 || width_ > textureLimit || height_ > textureLimit ||
            pixelsPerUnit_ < 16 || pixelsPerUnit_ > 1024) return false;
        for (std::size_t i = 0; i < frames_.size(); ++i) {
            const auto* record = metadata.data() + headerBytes + i * frameBytes;
            auto& frame = frames_[i];
            frame = {Unsigned16(record), Unsigned16(record + 2), Unsigned16(record + 4), Unsigned16(record + 6),
                Signed16(record + 8), Signed16(record + 10)};
            if (frame.width <= 0 || frame.height <= 0 || frame.x + frame.width > width_ ||
                frame.y + frame.height > height_ || std::abs(frame.anchorX) > textureLimit ||
                std::abs(frame.anchorY) > textureLimit) return false;
        }

        ComPtr<ID3D11ShaderResourceView> view;
        D3D11_BUFFER_DESC uniform{};
        uniform.ByteWidth = sizeof(SpriteQuad);
        uniform.Usage = D3D11_USAGE_DEFAULT;
        uniform.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (!LoadPngTexture(device, directory / L"player_atlas.png", width_, height_, view) ||
            FAILED(device->CreateBuffer(&uniform, nullptr, &constants_))) return false;
        view_ = view;
        return true;
    } catch (...) {
        return false;
    }
}

void PlayerSprite::Draw(ID3D11DeviceContext* context, const SpriteQuad& quad) const
{
    if (!context || !Ready() || quad.rect[2] <= 0 || quad.rect[3] <= 0 ||
        !std::all_of(quad.rect.begin(), quad.rect.end(), [](float value) { return std::isfinite(value); }) ||
        !std::all_of(quad.uv.begin(), quad.uv.end(), [](float value) { return std::isfinite(value); })) return;
    context->UpdateSubresource(constants_.Get(), 0, nullptr, &quad, 0, 0);
    context->VSSetConstantBuffers(2, 1, constants_.GetAddressOf());
    context->PSSetShaderResources(0, 1, view_.GetAddressOf());
    context->Draw(6, 0);
    ID3D11ShaderResourceView* none = nullptr;
    context->PSSetShaderResources(0, 1, &none);
}
