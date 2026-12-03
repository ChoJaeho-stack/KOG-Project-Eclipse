#include "CharacterRenderer.h"
#include "RenderLayout.h"
#include <wincodec.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>

namespace Character3D {
namespace {
using Microsoft::WRL::ComPtr;
using namespace DirectX;

void Check(HRESULT hr)
{
    if (FAILED(hr)) throw std::runtime_error("Character DirectX resource creation failed");
}
namespace Bytecode {
#include "VSCharacter.bytecode.h"
#include "PSCharacter.bytecode.h"
#include "VSContact.bytecode.h"
#include "PSContact.bytecode.h"
}
struct Transforms { XMFLOAT4X4 clip, normal; };
struct Surface { XMFLOAT4 color; float unlit, cutoff, metallic, roughness, skin, costume, pad[2]; };
struct Lighting { XMFLOAT4 ambient, key, shadow, params; };

ComPtr<ID3D11Buffer> Buffer(ID3D11Device* device, UINT size, UINT flags, const void* source = nullptr)
{
    const D3D11_BUFFER_DESC desc{size, source ? D3D11_USAGE_IMMUTABLE : D3D11_USAGE_DEFAULT, flags, 0, 0, 0};
    const D3D11_SUBRESOURCE_DATA initial{source, 0, 0};
    ComPtr<ID3D11Buffer> buffer;
    Check(device->CreateBuffer(&desc, source ? &initial : nullptr, &buffer));
    return buffer;
}

ComPtr<ID3D11ShaderResourceView> Texture(ID3D11Device* device, UINT width, UINT height, const void* pixels)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA initial{pixels, width * 4, 0};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    UINT support = 0;
    const bool mips = (width>1 || height>1) && SUCCEEDED(device->CheckFormatSupport(desc.Format,&support)) &&
        (support & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) != 0;
    if (mips) {
        desc.MipLevels = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
        desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        Check(device->CreateTexture2D(&desc,nullptr,&texture));
        Check(device->CreateShaderResourceView(texture.Get(),nullptr,&view));
        ComPtr<ID3D11DeviceContext> context;
        device->GetImmediateContext(&context);
        context->UpdateSubresource(texture.Get(),0,nullptr,pixels,width*4,0);
        context->GenerateMips(view.Get());
        return view;
    }
    Check(device->CreateTexture2D(&desc, &initial, &texture));
    Check(device->CreateShaderResourceView(texture.Get(), nullptr, &view));
    return view;
}

struct ComApartment {
    HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComApartment() { if (SUCCEEDED(status)) CoUninitialize(); }
};

std::vector<unsigned char> PngPixelsOnly(const std::vector<unsigned char>& bytes)
{
    const std::array<unsigned char,16> header{137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R'};
    const auto be = [&](size_t offset) {
        return (unsigned(bytes[offset]) << 24) | (unsigned(bytes[offset+1]) << 16) |
            (unsigned(bytes[offset+2]) << 8) | unsigned(bytes[offset+3]);
    };
    if (bytes.size() < 45 || !std::equal(header.begin(),header.end(),bytes.begin()) ||
        !be(16) || !be(20) || be(16) > 2048 || be(20) > 2048)
        throw std::runtime_error("Invalid model PNG header");
    std::vector<unsigned char> clean(bytes.begin(), bytes.begin()+33);
    bool data = false;
    for (size_t offset = 33; bytes.size()-offset >= 12;) {
        const auto length = be(offset);
        if (length > bytes.size()-offset-12) break;
        const auto* tag = bytes.data()+offset+4;
        const auto next = offset+12+length;
        const auto is = [&](const char* name) { return std::equal(tag,tag+4,name); };
        if (is("IEND") && !length && next == bytes.size() && data) {
            clean.insert(clean.end(), bytes.data()+offset, bytes.data()+next);
            return clean;
        }
        if (is("IDAT") || is("PLTE") || is("tRNS")) {
            clean.insert(clean.end(), bytes.data()+offset, bytes.data()+next);
            data |= is("IDAT") && length != 0;
        } else if (!(tag[0] & 32)) break; // Unknown critical chunk.
        offset = next;
    }
    throw std::runtime_error("Invalid model PNG chunks");
}

ComPtr<ID3D11ShaderResourceView> Decode(ID3D11Device* device, IWICImagingFactory* factory,
    Image& image, size_t& remaining)
{
    auto clean = image.png ? PngPixelsOnly(image.bytes) : std::vector<unsigned char>{};
    auto& bytes = image.png ? clean : image.bytes;
    if (image.png ? (bytes.size() < 33 || bytes[0] != 137 || bytes[1] != 'P') :
        (bytes[0] != 255 || bytes[1] != 216)) throw std::runtime_error("Invalid image signature");
    ComPtr<IWICBitmapDecoder> decoder;
    Check(CoCreateInstance(image.png ? CLSID_WICPngDecoder : CLSID_WICJpegDecoder, nullptr,
        CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&decoder)));
    ComPtr<IWICStream> stream;
    Check(factory->CreateStream(&stream));
    Check(stream->InitializeFromMemory(bytes.data(), static_cast<DWORD>(bytes.size())));
    Check(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand));
    UINT w = 0, h = 0, count = 0;
    Check(decoder->GetFrameCount(&count));
    if (count != 1) throw std::runtime_error("Invalid image frame count");
    ComPtr<IWICBitmapFrameDecode> frame;
    Check(decoder->GetFrame(0, &frame));
    Check(frame->GetSize(&w, &h));
    if (!w || !h || w > 2048 || h > 2048 || size_t(w) * h * 4 > remaining)
        throw std::runtime_error("Image exceeds character budget");
    const auto size = w * h * 4;
    remaining -= size;
    ComPtr<IWICFormatConverter> converter;
    Check(factory->CreateFormatConverter(&converter));
    Check(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
        nullptr, 0, WICBitmapPaletteTypeCustom));
    std::vector<unsigned char> pixels(size);
    Check(converter->CopyPixels(nullptr,w*4,size,pixels.data()));
    return Texture(device,w,h,pixels.data());
}

// The pass leaves targets, viewport and topology untouched, and restores only the slots it binds.
struct PassState {
    ID3D11DeviceContext* c;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> vb, ib, vsCb, psCb, bones, lightVs, lightPs;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11ShaderResourceView> texture;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> depth;
    ComPtr<ID3D11BlendState> blend;
    float blendFactors[4]{};
    UINT sampleMask = 0;
    UINT stride = 0, offset = 0, indexOffset = 0, stencil = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    explicit PassState(ID3D11DeviceContext* context) : c(context)
    {
        c->IAGetInputLayout(&layout);
        c->IAGetVertexBuffers(0,1,&vb,&stride,&offset);
        c->IAGetIndexBuffer(&ib,&format,&indexOffset);
        c->VSGetShader(&vs,nullptr,nullptr);
        c->PSGetShader(&ps,nullptr,nullptr);
        c->VSGetConstantBuffers(4,1,&vsCb);
        c->VSGetConstantBuffers(6,1,&bones);
        c->VSGetConstantBuffers(7,1,&lightVs);
        c->PSGetConstantBuffers(7,1,&lightPs);
        c->OMGetBlendState(&blend,blendFactors,&sampleMask);
        c->PSGetConstantBuffers(5,1,&psCb);
        c->PSGetShaderResources(0,1,&texture);
        c->PSGetSamplers(0,1,&sampler);
        c->RSGetState(&raster);
        c->OMGetDepthStencilState(&depth,&stencil);
    }
    ~PassState()
    {
        c->IASetInputLayout(layout.Get());
        c->IASetVertexBuffers(0,1,vb.GetAddressOf(),&stride,&offset);
        c->IASetIndexBuffer(ib.Get(),format,indexOffset);
        c->VSSetShader(vs.Get(),nullptr,0);
        c->PSSetShader(ps.Get(),nullptr,0);
        c->VSSetConstantBuffers(4,1,vsCb.GetAddressOf());
        c->VSSetConstantBuffers(6,1,bones.GetAddressOf());
        c->VSSetConstantBuffers(7,1,lightVs.GetAddressOf());
        c->PSSetConstantBuffers(7,1,lightPs.GetAddressOf());
        c->OMSetBlendState(blend.Get(),blendFactors,sampleMask);
        c->PSSetConstantBuffers(5,1,psCb.GetAddressOf());
        c->PSSetShaderResources(0,1,texture.GetAddressOf());
        c->PSSetSamplers(0,1,sampler.GetAddressOf());
        c->RSSetState(raster.Get());
        c->OMSetDepthStencilState(depth.Get(),stencil);
    }
};
}

bool ModelRenderer::Load(ID3D11Device* device, const std::filesystem::path& path, LoadError* error,
    CharacterProfile profile) noexcept
{
    LoadError failure = LoadError::Graphics;
    try {
        ModelRenderer next;
        auto& model = next.model_;
        Check(device ? S_OK : E_POINTER);
        if (!LoadModel(path, model, error)) return false;
        const bool costume = profile == CharacterProfile::VroidCostume;
        if (costume) model.modelHeight *= 1.20f;
        failure = LoadError::Texture;
        {
            ComApartment apartment;
            if (apartment.status != RPC_E_CHANGED_MODE) Check(apartment.status);
            ComPtr<IWICImagingFactory> factory;
            if (!model.images.empty()) Check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,
                CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
            size_t remaining = (costume ? 112u : 64u) * 1024 * 1024;
            for (auto& image : model.images) next.textures_.push_back(Decode(device,factory.Get(),image,remaining));
        }
        failure = LoadError::Graphics;
        const unsigned white = 0xffffffffu;
        next.white_ = Texture(device,1,1,&white);
        next.vertices_ = Buffer(device,static_cast<UINT>(model.vertices.size()*sizeof(Vertex)),
            D3D11_BIND_VERTEX_BUFFER,model.vertices.data());
        next.indices_ = Buffer(device,static_cast<UINT>(model.indices.size()*sizeof(unsigned)),
            D3D11_BIND_INDEX_BUFFER,model.indices.data());
        next.transform_ = Buffer(device,sizeof(Transforms),D3D11_BIND_CONSTANT_BUFFER);
        next.bones_ = Buffer(device,sizeof(Palette),D3D11_BIND_CONSTANT_BUFFER);
        next.lighting_ = Buffer(device,sizeof(Lighting),D3D11_BIND_CONSTANT_BUFFER);
        for (const auto& m : model.materials) {
            const bool blend = m.cutoff < -1;
            next.hasBlend_ |= blend;
            const Surface surface{m.color,m.unlit,m.cutoff,m.metallic,m.roughness,m.skin,
                costume && !blend ? 1.0f : 0.0f,{}};
            next.materials_.push_back(Buffer(device,sizeof(surface),D3D11_BIND_CONSTANT_BUFFER,&surface));
        }
        Check(device->CreateVertexShader(Bytecode::VSContact,sizeof(Bytecode::VSContact),nullptr,&next.shadowVs_));
        Check(device->CreatePixelShader(Bytecode::PSContact,sizeof(Bytecode::PSContact),nullptr,&next.shadowPs_));
        Check(device->CreateVertexShader(Bytecode::VSCharacter,sizeof(Bytecode::VSCharacter),nullptr,&next.vs_));
        Check(device->CreatePixelShader(Bytecode::PSCharacter,sizeof(Bytecode::PSCharacter),nullptr,&next.ps_));
        const D3D11_INPUT_ELEMENT_DESC input[]{
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,position),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,normal),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(Vertex,uv),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"BLENDINDICES",0,DXGI_FORMAT_R32G32B32A32_UINT,0,offsetof(Vertex,joints),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"BLENDWEIGHT",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,offsetof(Vertex,weights),D3D11_INPUT_PER_VERTEX_DATA,0}};
        Check(device->CreateInputLayout(input,5,Bytecode::VSCharacter,sizeof(Bytecode::VSCharacter),&next.layout_));
        D3D11_SAMPLER_DESC sampler{};
        sampler.Filter = D3D11_FILTER_ANISOTROPIC;
        sampler.MaxAnisotropy = 4;
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sampler.MaxLOD = D3D11_FLOAT32_MAX;
        Check(device->CreateSamplerState(&sampler,&next.sampler_));
        D3D11_RASTERIZER_DESC raster{};
        raster.FillMode = D3D11_FILL_SOLID;
        // Double-sided fabric and reflected glTF node transforms are supported.
        raster.CullMode = D3D11_CULL_NONE;
        raster.DepthClipEnable = TRUE;
        raster.MultisampleEnable = TRUE;
        Check(device->CreateRasterizerState(&raster,&next.raster_));
        D3D11_DEPTH_STENCIL_DESC depth{};
        depth.DepthEnable = TRUE;
        depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        Check(device->CreateDepthStencilState(&depth,&next.depth_));
        depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        Check(device->CreateDepthStencilState(&depth,&next.shadowDepth_));
        D3D11_BLEND_DESC shadowBlend{};
        shadowBlend.RenderTarget[0] = {TRUE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,
            D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
        Check(device->CreateBlendState(&shadowBlend,&next.shadowBlend_));
        shadowBlend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
        Check(device->CreateBlendState(&shadowBlend,&next.transparentBlend_));
        // The immutable GPU resources are now authoritative.
        std::vector<Vertex>().swap(model.vertices);
        std::vector<unsigned>().swap(model.indices);
        std::vector<Image>().swap(model.images);
        *this = std::move(next);
        if (error) *error = LoadError::None;
        return true;
    } catch (const std::bad_alloc&) {
        failure = LoadError::Memory;
    } catch (...) {
    }
    if (error) *error = failure;
    return false;
}

void ModelRenderer::Draw(ID3D11DeviceContext* c, float x, float y, int facing,
    float cameraX, float cameraY, float halfWidth, float span, MotionFrame motion, const SceneLighting& light)
{
    if (!Ready() || !c || halfWidth <= 0 || span <= 0) return;
    const PassState before(c);
    const Lighting scene{{light.ambient.x,light.ambient.y,light.ambient.z,0},
        {light.key.x,light.key.y,light.key.z,0},
        {(light.shadowX-cameraX)/halfWidth,(light.shadowY-cameraY)*2/span,light.shadowWidth/halfWidth,.088f*2/span},
        {(StageViewZ-1.02f-StageNear)/(StageFar-StageNear),light.shadowStrength,0,0}};
    c->UpdateSubresource(lighting_.Get(),0,nullptr,&scene,0,0);
    c->PSSetConstantBuffers(7,1,lighting_.GetAddressOf());
    c->RSSetState(raster_.Get());
    if (light.shadowStrength>0 && light.shadowWidth>0) {
        c->IASetInputLayout(nullptr);
        c->VSSetShader(shadowVs_.Get(),nullptr,0);
        c->PSSetShader(shadowPs_.Get(),nullptr,0);
        c->VSSetConstantBuffers(7,1,lighting_.GetAddressOf());
        c->OMSetDepthStencilState(shadowDepth_.Get(),0);
        c->OMSetBlendState(shadowBlend_.Get(),nullptr,0xffffffffu);
        c->Draw(6,0);
        c->OMSetBlendState(before.blend.Get(),before.blendFactors,before.sampleMask);
    }
    const auto world = World(model_,x,y,facing);
    const auto view = XMMatrixTranslation(-cameraX,-cameraY,StageViewZ);
    const auto projection = XMMatrixOrthographicLH(2*halfWidth,span,StageNear,StageFar);
    // World uses only a uniform scale, so normalization in the shader removes it.
    Transforms transforms;
    XMStoreFloat4x4(&transforms.clip,world*view*projection);
    XMStoreFloat4x4(&transforms.normal,world);
    c->UpdateSubresource(transform_.Get(),0,nullptr,&transforms,0,0);
    const UINT stride = sizeof(Vertex), offset = 0;
    c->IASetInputLayout(layout_.Get());
    c->IASetVertexBuffers(0,1,vertices_.GetAddressOf(),&stride,&offset);
    c->IASetIndexBuffer(indices_.Get(),DXGI_FORMAT_R32_UINT,0);
    c->VSSetShader(vs_.Get(),nullptr,0);
    c->PSSetShader(ps_.Get(),nullptr,0);
    c->VSSetConstantBuffers(4,1,transform_.GetAddressOf());
    if (model_.rig.Animated() && animator_.Update(model_.rig,motion,palette_))
        c->UpdateSubresource(bones_.Get(),0,nullptr,palette_.data(),0,0);
    c->VSSetConstantBuffers(6,1,bones_.GetAddressOf());
    c->PSSetSamplers(0,1,sampler_.GetAddressOf());
    c->OMSetDepthStencilState(depth_.Get(),0);
    c->RSSetState(raster_.Get());
    const auto draw = [&](const Mesh& mesh) {
        const auto& material = model_.materials[mesh.material];
        c->PSSetConstantBuffers(5,1,materials_[mesh.material].GetAddressOf());
        auto* texture = material.image < 0 ? white_.Get() : textures_[material.image].Get();
        c->PSSetShaderResources(0,1,&texture);
        c->DrawIndexed(mesh.count,mesh.first,0);
    };
    c->OMSetBlendState(nullptr,nullptr,0xffffffffu);
    for (const auto& mesh : model_.meshes)
        if (model_.materials[mesh.material].cutoff >= -1) draw(mesh);
    if (!hasBlend_) return;
    // The avatar authors its iris, highlights, lashes and eyebrows in layer order.
    c->OMSetDepthStencilState(shadowDepth_.Get(),0);
    c->OMSetBlendState(transparentBlend_.Get(),nullptr,0xffffffffu);
    for (const auto& mesh : model_.meshes)
        if (model_.materials[mesh.material].cutoff < -1) draw(mesh);
}
}



