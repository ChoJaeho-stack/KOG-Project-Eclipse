#pragma once
#include "EnemyAnimation.h"
#include "ForestArt.h"
#include "PngTexture.h"

class SpriteAtlasBatch {
public:
    struct Instance { std::array<float,4> rect,uv,color; };
    bool Load(ID3D11Device*,const std::filesystem::path&,const wchar_t* png,const wchar_t* metadata,
        const char* signature,std::size_t count) noexcept;
    bool Ready() const noexcept { return view_ != nullptr; }
    SpriteQuad Quad(unsigned frame,float x,float y,int facing,float sx,float sy) const noexcept;
    bool Upload(ID3D11DeviceContext*,const Instance*,std::size_t count) noexcept;
    void Draw(ID3D11DeviceContext*) const noexcept;
private:
    std::array<SpriteFrame,EnemyAnimation::FrameCount> frames_{};
    std::size_t framesUsed_=0;
    int width_=0,height_=0,ppu_=0;
    UINT instances_=0;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer_;
};

class EnemySprites {
public:
    bool Load(ID3D11Device* device,const std::filesystem::path& path) noexcept {
        return atlas_.Load(device,path,L"enemy_atlas.png",L"enemy_atlas.bin","EEN1",EnemyAnimation::FrameCount);
    }
    bool Ready() const noexcept { return atlas_.Ready(); }
    bool Prepare(ID3D11DeviceContext*,const Monster*,std::size_t,const StageArt&,unsigned ticks,
        float terminalSeconds = 0,bool settled = false,unsigned activeMask = ~0u) noexcept;
    void Draw(ID3D11DeviceContext* context) const noexcept { atlas_.Draw(context); }
private:
    SpriteAtlasBatch atlas_;
};
