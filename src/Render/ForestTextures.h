#pragma once

#include "ForestArt.h"
#include "PngTexture.h"

class ForestTextures {
public:
    bool Load(ID3D11Device* device, const std::filesystem::path& directory) noexcept;
    bool Ready() const noexcept { return view_ != nullptr; }
    const ForestImages& Images() const noexcept { return images_; }
    bool Draw(ID3D11DeviceContext* context, const StageArt& art, const ForestBatch& batch) const noexcept;

private:
    ForestImages images_{};
    int width_ = 0, height_ = 0;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
};
