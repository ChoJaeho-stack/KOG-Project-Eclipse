#pragma once
#include <d3d11.h>
#include <wrl/client.h>

namespace Character3D {
// Optional world MSAA. UI and the swap chain retain their original 1x targets.
struct MultisampleScene {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> color;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depth;

    bool Create(ID3D11Device* device, UINT width, UINT height) noexcept
    {
        if (!device || !width || !height || static_cast<UINT64>(width)*height>1920ull*1080) return false;
        UINT colorLevels=0, depthLevels=0;
        if (FAILED(device->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM,2,&colorLevels)) || !colorLevels ||
            FAILED(device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT,2,&depthLevels)) || !depthLevels)
            return false;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=width; desc.Height=height; desc.MipLevels=desc.ArraySize=1;
        desc.SampleDesc.Count=2;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BindFlags=D3D11_BIND_RENDER_TARGET;
        MultisampleScene next;
        if (FAILED(device->CreateTexture2D(&desc,nullptr,&next.color)) ||
            FAILED(device->CreateRenderTargetView(next.color.Get(),nullptr,&next.target))) return false;
        desc.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
        desc.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> depthBuffer;
        if (FAILED(device->CreateTexture2D(&desc,nullptr,&depthBuffer)) ||
            FAILED(device->CreateDepthStencilView(depthBuffer.Get(),nullptr,&next.depth))) return false;
        *this=std::move(next);
        return true;
    }

    void Resolve(ID3D11DeviceContext* context, ID3D11Resource* destination) const noexcept
    {
        if (!context || !destination || !color) return;
        context->OMSetRenderTargets(0,nullptr,nullptr);
        context->ResolveSubresource(destination,0,color.Get(),0,DXGI_FORMAT_R8G8B8A8_UNORM);
    }
};
}
