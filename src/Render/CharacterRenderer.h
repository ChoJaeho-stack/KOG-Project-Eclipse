#pragma once
#include "CharacterModel.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace Character3D {
struct SceneLighting {
    DirectX::XMFLOAT3 ambient{.87f,.90f,1.0f}, key{1.0f,.94f,.85f};
    float shadowY=0, shadowWidth=0, shadowX=0, shadowStrength=0;
};

enum class CharacterProfile { Standard, VroidCostume };

class ModelRenderer {
public:
    bool Load(ID3D11Device* device, const std::filesystem::path& path, LoadError* error = nullptr,
        CharacterProfile profile = CharacterProfile::Standard) noexcept;
    bool Animated() const noexcept { return model_.rig.Animated(); }
    bool Ready() const noexcept { return indices_ != nullptr; }
    void Draw(ID3D11DeviceContext* context, float x, float y, int facing,
        float cameraX, float cameraY, float halfWidth, float span, MotionFrame motion = {}, const SceneLighting& lighting = {});
private:
    Model model_;
    bool hasBlend_ = false;
    Animator animator_;
    Palette palette_{};
    Microsoft::WRL::ComPtr<ID3D11Buffer> bones_;
    std::vector<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> textures_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> white_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> vertices_, indices_, transform_, lighting_;
    std::vector<Microsoft::WRL::ComPtr<ID3D11Buffer>> materials_;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> layout_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vs_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> ps_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> raster_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depth_, shadowDepth_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> shadowVs_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shadowPs_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> shadowBlend_, transparentBlend_;
};
}



