#pragma once

#include "PlayerAnimation.h"

#include <d3d11.h>
#include <wrl/client.h>
#include <filesystem>

class PlayerSprite {
public:
    bool Load(ID3D11Device* device, const std::filesystem::path& directory) noexcept;
    void Draw(ID3D11DeviceContext* context, const SpriteQuad& quad) const;
    bool Ready() const noexcept { return view_ != nullptr; }
    SpriteQuad Quad(std::size_t index, float x, float y, int facing, float sx, float sy,
        float displayScale = 1.0f) const noexcept
    {
        if (!Ready() || index >= frames_.size()) return {};
        return ProjectPlayerSprite(frames_[index], width_, height_, pixelsPerUnit_, x, y, facing, sx, sy, displayScale);
    }

private:
    std::array<SpriteFrame, PlayerFrameCount> frames_{};
    int width_ = 0, height_ = 0, pixelsPerUnit_ = 0;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
};
