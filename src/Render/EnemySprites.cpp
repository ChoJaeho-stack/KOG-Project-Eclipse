#include "EnemySprites.h"
#include <cstring>
#include <fstream>

using Microsoft::WRL::ComPtr;
namespace {
int U16(const unsigned char* p) noexcept { return p[0] | (p[1]<<8); }
int S16(const unsigned char* p) noexcept { const int v=U16(p); return v<32768 ? v : v-65536; }
static_assert(sizeof(SpriteAtlasBatch::Instance)==48);
}

bool SpriteAtlasBatch::Load(ID3D11Device* device,const std::filesystem::path& directory,
    const wchar_t* png,const wchar_t* metadata,const char* signature,std::size_t count) noexcept
{
    if(view_) return true;
    if(!device || directory.empty() || !count || count>frames_.size()) return false;
    try {
        std::array<unsigned char,12+EnemyAnimation::FrameCount*12> bytes{};
        std::ifstream file(directory/metadata,std::ios::binary);
        if(!file.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(12+count*12)) ||
            file.peek()!=std::char_traits<char>::eof() || std::memcmp(bytes.data(),signature,4)!=0 ||
            U16(bytes.data()+8)!=static_cast<int>(count)) return false;
        const int w=U16(bytes.data()+4),h=U16(bytes.data()+6),ppu=U16(bytes.data()+10);
        if(w<16 || h<16 || w>4096 || h>4096 || ppu<16 || ppu>1024) return false;
        auto frames=frames_;
        for(std::size_t i=0;i<count;++i) {
            const auto* p=bytes.data()+12+i*12;
            const SpriteFrame f{U16(p),U16(p+2),U16(p+4),U16(p+6),S16(p+8),S16(p+10)};
            if(f.x<2 || f.y<2 || f.width<2 || f.height<2 || f.x+f.width>w-2 || f.y+f.height>h-2 ||
                f.anchorX < -f.width || f.anchorX > f.width*2 ||
                f.anchorY < -f.height || f.anchorY > f.height*2) return false;
            frames[i]=f;
        }
        ComPtr<ID3D11ShaderResourceView> texture;
        ComPtr<ID3D11Buffer> constant;
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=sizeof(Instance)*ForestBatchCapacity;d.Usage=D3D11_USAGE_DYNAMIC;
        d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        if(!LoadPngTexture(device,directory/png,w,h,texture) ||
            FAILED(device->CreateBuffer(&d,nullptr,&constant))) return false;
        frames_=frames;framesUsed_=count;width_=w;height_=h;ppu_=ppu;
        view_=std::move(texture);buffer_=std::move(constant);
        return true;
    } catch(...) { return false; }
}

bool EnemySprites::Prepare(ID3D11DeviceContext* context,const Monster* monsters,std::size_t count,
    const StageArt& art,unsigned ticks,float terminalSeconds,bool settled,unsigned activeMask) noexcept
{
    if(!context || !atlas_.Ready() || (!monsters && count) || count>ForestBatchCapacity/2 || count>32 ||
        !(art.halfWidth>0) || !(art.span>0)) return false;
    std::array<SpriteAtlasBatch::Instance,ForestBatchCapacity> data{};
    std::size_t instances=0;

    const float sx=1/art.halfWidth,sy=2/art.span;
    const auto append=[&](const SpriteQuad& q,float opacity){
        data[instances++]={q.rect,q.uv,{opacity,opacity,opacity,opacity}};
    };
    const auto visible=[&](const Monster& m){
        return EnemyAnimation::Supported(m.Kind()) && art.Visible(m.X(),.9f,2.25f,1.5f);
    };
    for(std::size_t i=0;i<count;++i) {
        if ((activeMask & (1u << i)) == 0) continue;
        const auto& m=monsters[i];
        if(!visible(m)) continue;
        const auto pose=EnemyAnimation::Frame(m,ticks,terminalSeconds);
        auto shadow=atlas_.Quad(EnemyAnimation::Shadow,
            m.X()-art.cameraX,pose.ground-art.cameraY,1,sx,sy);
        shadow.rect[0]-=shadow.rect[2]*.275f;
        shadow.rect[2]*=1.55f;
        append(shadow,pose.corpse?.55f:.8f);
    }
    for(std::size_t i=0;i<count;++i) {
        if ((activeMask & (1u << i)) == 0) continue;
        const auto& m=monsters[i];
        if(!visible(m)) continue;
        const auto pose=EnemyAnimation::Frame(m,ticks,terminalSeconds,settled);
        append(atlas_.Quad(pose.frame,
            m.X()-art.cameraX,pose.ground-art.cameraY,m.Facing(),sx,sy),1);

    }
    return atlas_.Upload(context,data.data(),instances);
}

SpriteQuad SpriteAtlasBatch::Quad(unsigned frame,float x,float y,int facing,float sx,float sy) const noexcept
{
    if (frame>=framesUsed_ || !Ready()) return {};
    return ProjectPlayerSprite(frames_[frame],width_,height_,ppu_,x,y,facing,sx,sy);
}

bool SpriteAtlasBatch::Upload(ID3D11DeviceContext* context,const Instance* data,std::size_t count) noexcept
{
    instances_=0;
    if(!context || !Ready() || count>ForestBatchCapacity || (!data && count)) return false;
    if(!count) return true;
    D3D11_MAPPED_SUBRESOURCE map{};
    if(FAILED(context->Map(buffer_.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map))) return false;
    std::memcpy(map.pData,data,count*sizeof(Instance));
    context->Unmap(buffer_.Get(),0);
    instances_=static_cast<UINT>(count);
    return true;
}
void SpriteAtlasBatch::Draw(ID3D11DeviceContext* c) const noexcept
{
    if(!instances_ || !view_) return;
    c->VSSetConstantBuffers(3,1,buffer_.GetAddressOf());
    c->PSSetShaderResources(0,1,view_.GetAddressOf());
    c->DrawInstanced(6,instances_,0,0);
    ID3D11ShaderResourceView* none=nullptr;
    c->PSSetShaderResources(0,1,&none);
}



