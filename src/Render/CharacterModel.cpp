#include "CharacterModel.h"

#include <windows.h>
#include "GltfJson.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cfloat>
#include <cstring>
#include <limits>
#include <stdexcept>

using namespace DirectX;
using JsonObject = Character3D::GltfJson::View;
using JsonArray = Character3D::GltfJson::View;

namespace Character3D {
namespace {
using Bytes = std::vector<unsigned char>;
constexpr size_t MiB = 1024 * 1024;
constexpr unsigned MaxVertices = 500000, MaxIndices = 1500000;
constexpr wchar_t Unlit[] = L"KHR_materials_unlit";

void Require(bool condition)
{
    if (!condition) throw std::runtime_error("Invalid or unsupported character GLB");
}
struct LocalFile {
    HANDLE value;
    ~LocalFile() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};

Bytes Read(const std::filesystem::path& path, LoadError& error)
{
    // Only the caller-provided local asset is opened; GLB URIs are never used.
    const LocalFile file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    if (file.value == INVALID_HANDLE_VALUE) {
        const DWORD reason = GetLastError();
        if (reason == ERROR_FILE_NOT_FOUND || reason == ERROR_PATH_NOT_FOUND) error = LoadError::Missing;
        Require(false);
    }
    BY_HANDLE_FILE_INFORMATION info{};
    Require(GetFileType(file.value) == FILE_TYPE_DISK && GetFileInformationByHandle(file.value, &info) &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)));
    error = LoadError::FileSize;
    Require(info.nFileSizeHigh == 0 && info.nFileSizeLow >= 28 && info.nFileSizeLow <= 64 * MiB);
    error = LoadError::Read;
    Bytes bytes(info.nFileSizeLow);
    DWORD read = 0;
    Require(ReadFile(file.value, bytes.data(), info.nFileSizeLow, &read, nullptr) && read == info.nFileSizeLow);
    return bytes;
}

unsigned U32(const unsigned char* p)
{
    return unsigned(p[0]) | (unsigned(p[1]) << 8) | (unsigned(p[2]) << 16) | (unsigned(p[3]) << 24);
}
unsigned UInt(double n)
{
    Require(n >= 0 && n <= (std::numeric_limits<unsigned>::max)() && std::floor(n) == n);
    return static_cast<unsigned>(n);
}
float Float(double n)
{
    Require(std::isfinite(n) && std::abs(n) <= 1e6);
    return static_cast<float>(n);
}
unsigned Number(const JsonObject& o, std::wstring_view key, unsigned fallback = UINT_MAX)
{
    if (o.HasKey(key)) return UInt(o.GetNamedNumber(key));
    Require(fallback != UINT_MAX);
    return fallback;
}
JsonArray Array(const JsonObject& o, std::wstring_view key)
{
    return o.HasKey(key) ? o.GetNamedArray(key) : JsonArray{};
}
void ReadFloats(const JsonObject& o, std::wstring_view key, float* dest, unsigned count)
{
    if (!o.HasKey(key)) return;
    const auto values = o.GetNamedArray(key);
    Require(values.Size() == count);
    for (unsigned i = 0; i < count; ++i) dest[i] = Float(values.GetNumberAt(i));
}

struct Slice { const unsigned char* data; size_t length, stride; };
struct Accessor { Slice bytes; unsigned count, kind; };

class Decoder {
public:
    Decoder(JsonObject root, const unsigned char* bin, size_t length)
        : root_(root), views_(root.GetNamedArray(L"bufferViews")), accessors_(root.GetNamedArray(L"accessors")),
        nodes_(root.GetNamedArray(L"nodes")), meshes_(root.GetNamedArray(L"meshes")), bin_(bin), length_(length)
    {
        Require(views_.Size() <= 4096 && accessors_.Size() <= 4096 && nodes_.Size() <= 1024 && meshes_.Size() <= 1024);
    }

    Model Decode()
    {
        Require(root_.GetNamedObject(L"asset").GetNamedString(L"version") == L"2.0");
        const auto required = Array(root_, L"extensionsRequired");
        for (unsigned i = 0; i < required.Size(); ++i) Require(required.GetStringAt(i) == Unlit);
        const auto buffers = root_.GetNamedArray(L"buffers");
        Require(buffers.Size() == 1 && !buffers.GetObjectAt(0).HasKey(L"uri"));
        const auto declared = Number(buffers.GetObjectAt(0), L"byteLength");
        Require(declared <= length_ && length_ - declared < 4);
        length_ = declared;
        ReadMaterials();
        ReadSkin();
        const auto roots = root_.GetNamedArray(L"scenes").GetObjectAt(Number(root_, L"scene", 0)).GetNamedArray(L"nodes");
        seen_.resize(nodes_.Size());
        model_.low = {FLT_MAX, FLT_MAX, FLT_MAX};
        model_.high = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
        for (unsigned i = 0; i < roots.Size(); ++i)
            Node(UInt(roots.GetNumberAt(i)), XMMatrixIdentity(), 0, -1);
        ReadAnimations();
        Require(!model_.meshes.empty() && model_.high.y - model_.low.y >= 1e-4f);
        return std::move(model_);
    }

private:
    Slice View(unsigned index) const
    {
        const auto view = views_.GetObjectAt(index);
        const size_t offset = Number(view, L"byteOffset", 0), length = Number(view, L"byteLength");
        Require(Number(view, L"buffer") == 0 && offset <= length_ && length <= length_ - offset);
        return {bin_ + offset, length, Number(view, L"byteStride", 0)};
    }

    Accessor Access(unsigned index, std::wstring_view type, unsigned lanes, bool indices, bool weights = false) const
    {
        const auto a = accessors_.GetObjectAt(index);
        const bool normalized = a.GetNamedBoolean(L"normalized", false);
        const unsigned kind = Number(a, L"componentType"), count = Number(a, L"count");
        Require(!a.HasKey(L"sparse") && a.GetNamedString(L"type")==type);
        Require(normalized ? weights && (kind==5121 || kind==5123) :
            indices ? (kind==5121 || kind==5123 || kind==5125) : kind==5126);
        const size_t component = kind == 5121 ? 1 : kind == 5123 ? 2 : 4;
        const size_t element = component * lanes, offset = Number(a, L"byteOffset", 0);
        auto bytes = View(Number(a, L"bufferView"));
        if (!bytes.stride) bytes.stride = element;
        Require(count > 0 && count <= (indices ? MaxIndices : MaxVertices) && bytes.stride >= element &&
            bytes.stride <= 252 && bytes.stride % component == 0 && offset <= bytes.length &&
            element <= bytes.length - offset && count - 1 <= (bytes.length - offset - element) / bytes.stride);
        bytes.data += offset;
        return {bytes, count, kind};
    }

    static float At(Accessor a, unsigned i, unsigned lane)
    {
        float v;
        std::memcpy(&v, a.bytes.data + i * a.bytes.stride + lane * sizeof(float), sizeof(v));
        return Float(v);
    }

    static unsigned IntAt(Accessor a, unsigned i, unsigned lane)
    {
        const size_t component=a.kind==5121 ? 1 : a.kind==5123 ? 2 : 4;
        const auto* ptr=a.bytes.data+i*a.bytes.stride+lane*component;
        if (a.kind==5121) return ptr[0];
        if (a.kind==5123) return unsigned(ptr[0]) | (unsigned(ptr[1])<<8);
        return U32(ptr);
    }
    void ReadSkin()
    {
        const auto skins=Array(root_,L"skins");
        Require(skins.Size() <= 1);
        if (!skins.Size()) return;
        const auto skin=skins.GetObjectAt(0);
        const auto joints=skin.GetNamedArray(L"joints");
        Require(joints.Size() > 0 && joints.Size() <= MaxJoints && nodes_.Size() <= MaxRigNodes);
        nodeMap_.assign(nodes_.Size(),-1);
        const bool hasBind=skin.HasKey(L"inverseBindMatrices");
        const auto bind=hasBind ? Access(Number(skin,L"inverseBindMatrices"),L"MAT4",16,false) : Accessor{};
        Require(!hasBind || bind.count==joints.Size());
        std::vector<bool> jointSeen(nodes_.Size());
        for (unsigned i=0;i<joints.Size();++i) {
            const unsigned index=UInt(joints.GetNumberAt(i));
            Require(index<nodes_.Size() && !jointSeen[index]);
            jointSeen[index]=true;
            Joint item{index,{}};
            XMStoreFloat4x4(&item.inverseBind,XMMatrixIdentity());
            if (hasBind) {
                for (unsigned v=0;v<16;++v) item.inverseBind.m[v/4][v%4]=At(bind,i,v);
                const auto& m=item.inverseBind;
                Require(std::abs(m._14)<1e-5f && std::abs(m._24)<1e-5f && std::abs(m._34)<1e-5f &&
                    std::abs(m._44-1)<1e-5f && std::abs(XMVectorGetX(XMMatrixDeterminant(XMLoadFloat4x4(&m))))>1e-12f);
            }
            model_.rig.joints.push_back(item);
        }
    }

    void ReadAnimations()
    {
        auto& rig=model_.rig;
        if (rig.joints.empty()) return;
        std::array<XMMATRIX, MaxRigNodes> globals;
        Palette bindPalette{};
        for (unsigned i=0;i<rig.nodes.size();++i) {
            const auto local=TransformMatrix(rig.nodes[i].bind);
            const int parent=rig.nodes[i].parent;
            globals[i]=parent<0 ? local : local*globals[parent];
        }
        for (unsigned i=0;i<rig.joints.size();++i) {
            auto& joint=rig.joints[i];
            Require(nodeMap_[joint.node]>=0);
            joint.node=static_cast<unsigned>(nodeMap_[joint.node]);
            XMStoreFloat4x4(&bindPalette[i], XMLoadFloat4x4(&joint.inverseBind)*globals[joint.node]);
        }
        model_.low={FLT_MAX,FLT_MAX,FLT_MAX};
        model_.high={-FLT_MAX,-FLT_MAX,-FLT_MAX};
        for (const auto& v : model_.vertices) {
            const auto src=XMLoadFloat3(&v.position);
            const unsigned j[]{v.joints.x,v.joints.y,v.joints.z,v.joints.w};
            const float w[]{v.weights.x,v.weights.y,v.weights.z,v.weights.w};
            auto p=XMVectorZero();
            for(unsigned k=0;k<4;++k)
                if(w[k]>0) p=XMVectorMultiplyAdd(XMVector3TransformCoord(src,XMLoadFloat4x4(&bindPalette[j[k]])),
                    XMVectorReplicate(w[k]),p);
            XMFLOAT3 position=v.position;
            if(w[0]+w[1]+w[2]+w[3]>0) XMStoreFloat3(&position,p);
            Bounds(position);
        }

        const auto animations=Array(root_,L"animations");
        Require(animations.Size()<=64);
        size_t keys=0;
        for(unsigned i=0;i<animations.Size();++i) {
            const auto animation=animations.GetObjectAt(i);
            const auto name=animation.GetNamedString(L"name",L"");
            const auto alias= name==L"Skill K" ? std::wstring_view(L"SkillK") :
                name==L"Skill L" ? std::wstring_view(L"SkillL") : name;
            const auto found=std::find(MotionNames.begin(),MotionNames.end(),alias);
            if(found==MotionNames.end()) continue;
            auto& clip=rig.clips[static_cast<size_t>(found-MotionNames.begin())];
            Require(clip.tracks.empty());
            clip.name=name;
            const auto channels=animation.GetNamedArray(L"channels");
            const auto samplers=animation.GetNamedArray(L"samplers");
            Require(channels.Size()<=MaxRigNodes*3 && samplers.Size()<=MaxRigNodes*3);
            std::array<std::array<bool,3>,MaxRigNodes> seen{};
            for(unsigned c=0;c<channels.Size();++c) {
                const auto channel=channels.GetObjectAt(c);
                const auto target=channel.GetNamedObject(L"target");
                const auto path=target.GetNamedString(L"path");
                const auto node=Number(target,L"node");
                Require(node<nodeMap_.size() && nodeMap_[node]>=0);
                const auto compact=static_cast<unsigned>(nodeMap_[node]);
                Require(path==L"translation" || path==L"rotation" || path==L"scale");
                const auto kind=path==L"rotation" ? Channel::Rotation : path==L"scale" ? Channel::Scale : Channel::Translation;
                auto& present=seen[compact][static_cast<unsigned>(kind)];
                Require(!present);
                present=true;
                const auto sampler=samplers.GetObjectAt(Number(channel,L"sampler"));
                const auto interpolation=sampler.GetNamedString(L"interpolation",L"LINEAR");
                Require(interpolation==L"LINEAR" || interpolation==L"STEP");
                const auto input=Access(Number(sampler,L"input"),L"SCALAR",1,false);
                const bool rotation=kind==Channel::Rotation;
                const auto output=Access(Number(sampler,L"output"),rotation ? L"VEC4" : L"VEC3",rotation ? 4 : 3,false);
                Require(input.count==output.count && input.count<=2048 && keys+input.count<=200000);
                keys+=input.count;
                Track track{compact,kind,interpolation==L"STEP" ? Interpolation::Step : Interpolation::Linear,{},{}};
                for(unsigned k=0;k<input.count;++k) {
                    const float t=At(input,k,0);
                    Require(t>=0 && t<=120 && (!k || t>track.time.back()));
                    XMFLOAT4 value{At(output,k,0),At(output,k,1),At(output,k,2),rotation ? At(output,k,3) : 0};
                    if(rotation) {
                        const auto q=XMLoadFloat4(&value);
                        const auto l=XMVectorGetX(XMVector4LengthSq(q));
                        Require(l>.98f && l<1.02f);
                        XMStoreFloat4(&value,XMQuaternionNormalize(q));
                    } else if(kind==Channel::Scale)
                        Require(value.x>=.001f && value.y>=.001f && value.z>=.001f &&
                            value.x<=100 && value.y<=100 && value.z<=100);
                    track.time.push_back(t);
                    track.values.push_back(value);
                }
                clip.duration=std::max(clip.duration,track.time.back());
                clip.tracks.push_back(std::move(track));
            }
        }
    }

    void Bounds(const XMFLOAT3& p)
    {
        model_.low={std::min(model_.low.x,Float(p.x)),std::min(model_.low.y,Float(p.y)),
            std::min(model_.low.z,Float(p.z))};
        model_.high={std::max(model_.high.x,p.x),std::max(model_.high.y,p.y),std::max(model_.high.z,p.z)};
    }

    void ReadMaterials()
    {
        const auto images = Array(root_, L"images");
        const auto textures = Array(root_, L"textures");
        const auto materials = Array(root_, L"materials");
        Require(images.Size() <= 32 && textures.Size() <= 64 && materials.Size() <= 128);
        size_t encoded = 0;
        for (unsigned i = 0; i < images.Size(); ++i) {
            const auto image = images.GetObjectAt(i);
            const auto mime = image.GetNamedString(L"mimeType");
            Require(!image.HasKey(L"uri") && (mime == L"image/png" || mime == L"image/jpeg"));
            const auto bytes = View(Number(image, L"bufferView"));
            Require(!bytes.stride && bytes.length >= 3 && bytes.length <= 8 * MiB && encoded + bytes.length <= 24 * MiB);
            encoded += bytes.length;
            model_.images.push_back({Bytes(bytes.data, bytes.data + bytes.length), mime == L"image/png"});
        }
        for (unsigned i = 0; i < materials.Size(); ++i) {
            const auto source = materials.GetObjectAt(i);
            const auto pbr = source.GetNamedObject(L"pbrMetallicRoughness", JsonObject{});
            Material material;
            material.metallic = Float(pbr.GetNamedNumber(L"metallicFactor",1));
            material.roughness = Float(pbr.GetNamedNumber(L"roughnessFactor",1));
            Require(material.metallic>=0 && material.metallic<=1 && material.roughness>=0 && material.roughness<=1);
            const auto name=source.GetNamedString(L"name",L"");
            material.skin=name.find(L"_SKIN")!=std::wstring::npos || name.find(L"Skin |")==0 || name.find(L"V9 | painted ivory")==0 ? 1.0f : 0.0f;
            float color[]{1,1,1,1};
            ReadFloats(pbr, L"baseColorFactor", color, 4);
            for (float c : color) Require(c >= 0 && c <= 1);
            material.color = {color[0], color[1], color[2], color[3]};
            if (pbr.HasKey(L"baseColorTexture")) {
                const auto binding = pbr.GetNamedObject(L"baseColorTexture");
                Require(Number(binding, L"texCoord", 0) == 0 && !binding.HasKey(L"extensions"));
                const auto image = Number(textures.GetObjectAt(Number(binding, L"index")), L"source");
                Require(image < images.Size());
                material.image = static_cast<int>(image);
            }
            material.unlit = source.GetNamedObject(L"extensions", JsonObject{}).HasKey(Unlit) ? 1.0f : 0.0f;
            const auto alpha = source.GetNamedString(L"alphaMode", L"OPAQUE");
            Require(alpha == L"OPAQUE" || alpha == L"MASK" || alpha == L"BLEND");
            if (alpha == L"BLEND") material.cutoff = -2;
            if (alpha == L"MASK") {
                material.cutoff = Float(source.GetNamedNumber(L"alphaCutoff", .5));
                Require(material.cutoff >= 0);
            }
            model_.materials.push_back(material);
        }
        model_.materials.emplace_back();
        model_.materials.back().metallic = 0;
    }

    void Node(unsigned index, FXMMATRIX parent, unsigned depth, int rigParent)
    {
        Require(index < seen_.size() && !seen_[index] && depth <= 64);
        seen_[index] = true;
        const auto node = nodes_.GetObjectAt(index);
        const bool skinned=node.HasKey(L"skin");
        XMMATRIX local;
        if (node.HasKey(L"matrix")) {
            XMFLOAT4X4 m;
            float a[16]{};
            ReadFloats(node, L"matrix", a, 16);
            for (unsigned i = 0; i < 16; ++i) m.m[i / 4][i % 4] = a[i];
            Require(a[3] == 0 && a[7] == 0 && a[11] == 0 && a[15] == 1);
            local = XMLoadFloat4x4(&m);
        } else {
            float t[]{0,0,0}, q[]{0,0,0,1}, s[]{1,1,1};
            ReadFloats(node, L"translation", t, 3);
            ReadFloats(node, L"rotation", q, 4);
            ReadFloats(node, L"scale", s, 3);
            const auto rotation = XMVectorSet(q[0], q[1], q[2], q[3]);
            const float length = XMVectorGetX(XMVector4LengthSq(rotation));
            Require(length > .99f && length < 1.01f);
            local = XMMatrixScaling(s[0], s[1], s[2]) * XMMatrixRotationQuaternion(XMQuaternionNormalize(rotation))
                * XMMatrixTranslation(t[0], t[1], t[2]);
        }
        if (!model_.rig.joints.empty()) {
            Transform localPose;
            XMVECTOR scale, rotation, translation;
            Require(XMMatrixDecompose(&scale,&rotation,&translation,local));
            XMStoreFloat3(&localPose.scale,scale);
            XMStoreFloat4(&localPose.rotation,rotation);
            XMStoreFloat3(&localPose.translation,translation);
            Require(std::abs(localPose.scale.x)>1e-6f && std::abs(localPose.scale.y)>1e-6f &&
                std::abs(localPose.scale.z)>1e-6f);
            nodeMap_[index]=static_cast<int>(model_.rig.nodes.size());
            model_.rig.nodes.push_back({rigParent,localPose,std::wstring(node.GetNamedString(L"name",L""))});
            rigParent=nodeMap_[index];
        }
        const auto world = local * parent;
        if (skinned) Require(!model_.rig.joints.empty() && Number(node,L"skin")==0);
        if (node.HasKey(L"mesh")) {
            const auto primitives = meshes_.GetObjectAt(Number(node, L"mesh")).GetNamedArray(L"primitives");
            Require(primitives.Size() <= 256 - model_.meshes.size());
            const float det = XMVectorGetX(XMMatrixDeterminant(world));
            Require(std::isfinite(det) && std::abs(det) > 1e-18f);
            const auto normal = XMMatrixTranspose(XMMatrixInverse(nullptr, world));
            for (unsigned i = 0; i < primitives.Size(); ++i) Primitive(primitives.GetObjectAt(i), world, normal, skinned);
        }
        const auto children = Array(node, L"children");
        for (unsigned i = 0; i < children.Size(); ++i) Node(UInt(children.GetNumberAt(i)), world, depth + 1, rigParent);
    }

    void Primitive(JsonObject primitive, FXMMATRIX world, CXMMATRIX normal, bool skinned)
    {
        Require(Number(primitive, L"mode", 4) == 4 && !primitive.HasKey(L"targets"));
        const auto attrs = primitive.GetNamedObject(L"attributes");
        const auto p = Access(Number(attrs, L"POSITION"), L"VEC3", 3, false);
        const auto n = Access(Number(attrs, L"NORMAL"), L"VEC3", 3, false);
        const unsigned defaultMaterial = static_cast<unsigned>(model_.materials.size() - 1);
        const auto material = Number(primitive, L"material", defaultMaterial);
        Require(material <= defaultMaterial && (!primitive.HasKey(L"material") || material < defaultMaterial));
        const bool hasUv = attrs.HasKey(L"TEXCOORD_0");
        Require(hasUv || model_.materials[material].image == -1);
        const auto uv = hasUv ? Access(Number(attrs, L"TEXCOORD_0"), L"VEC2", 2, false) : Accessor{};
        Require(n.count == p.count && (!hasUv || uv.count == p.count) && p.count <= MaxVertices - model_.vertices.size());
        Require(!attrs.HasKey(L"JOINTS_1") && !attrs.HasKey(L"WEIGHTS_1"));
        const auto joints=skinned ? Access(Number(attrs,L"JOINTS_0"),L"VEC4",4,true) : Accessor{};
        const auto weights=skinned ? Access(Number(attrs,L"WEIGHTS_0"),L"VEC4",4,false,true) : Accessor{};
        Require(!skinned || (joints.kind!=5125 && joints.count==p.count && weights.count==p.count));
        const unsigned base = static_cast<unsigned>(model_.vertices.size());
        for (unsigned i = 0; i < p.count; ++i) {
            Vertex v{};
            const auto position=XMVectorSet(At(p,i,0),At(p,i,1),At(p,i,2),1);
            XMStoreFloat3(&v.position,skinned ? position : XMVector3TransformCoord(position,world));
            const auto sourceNormal=XMVectorSet(At(n,i,0),At(n,i,1),At(n,i,2),0);
            const auto direction=skinned ? sourceNormal : XMVector3TransformNormal(sourceNormal,normal);
            const float magnitude = XMVectorGetX(XMVector3LengthSq(direction));
            Require(std::isfinite(magnitude) && magnitude > 1e-20f);
            XMStoreFloat3(&v.normal, XMVector3Normalize(direction));
            if (hasUv) v.uv = {At(uv,i,0), At(uv,i,1)};
            if (skinned) {
                unsigned j[4]{};
                float w[4]{}, sum=0;
                for (unsigned k=0;k<4;++k) {
                    j[k]=IntAt(joints,i,k);
                    Require(j[k]<model_.rig.joints.size());
                    w[k]=weights.kind==5126 ? At(weights,i,k) :
                        static_cast<float>(IntAt(weights,i,k))/(weights.kind==5121 ? 255.0f : 65535.0f);
                    Require(w[k]>=0 && w[k]<=1);
                    sum+=w[k];
                }
                Require(sum>=.98f && sum<=1.02f);
                v.joints={j[0],j[1],j[2],j[3]};
                v.weights={w[0]/sum,w[1]/sum,w[2]/sum,w[3]/sum};
            }
            Bounds(v.position);
            model_.vertices.push_back(v);
        }
        const bool indexed = primitive.HasKey(L"indices");
        const auto a = indexed ? Access(Number(primitive, L"indices"), L"SCALAR", 1, true) : Accessor{};
        const unsigned count = indexed ? a.count : p.count;
        Require(count % 3 == 0 && count <= MaxIndices - model_.indices.size());
        model_.meshes.push_back({static_cast<unsigned>(model_.indices.size()), count, material});
        for (unsigned i = 0; i < count; ++i) {
            const auto* ptr = indexed ? a.bytes.data + i * a.bytes.stride : nullptr;
            const unsigned value = !indexed ? i : a.kind == 5121 ? ptr[0] : a.kind == 5123 ?
                unsigned(ptr[0]) | (unsigned(ptr[1]) << 8) : U32(ptr);
            Require(value < p.count);
            model_.indices.push_back(base + value);
        }
    }

    JsonObject root_;
    JsonArray views_, accessors_, nodes_, meshes_;
    const unsigned char* bin_;
    size_t length_;
    std::vector<bool> seen_;
    std::vector<int> nodeMap_;
    Model model_;
};
}

bool LoadModel(const std::filesystem::path& path, Model& output, LoadError* error) noexcept
{
    LoadError failure = LoadError::Read;
    try {
        const auto bytes = Read(path, failure);
        failure = LoadError::InvalidGlb;
        Require(U32(bytes.data()) == 0x46546c67 && U32(bytes.data() + 4) == 2 && U32(bytes.data() + 8) == bytes.size());
        const size_t jsonLength = U32(bytes.data() + 12);
        Require(U32(bytes.data() + 16) == 0x4e4f534a && jsonLength > 0 && jsonLength <= 4 * MiB &&
            jsonLength <= bytes.size() - 28 && jsonLength % 4 == 0);
        const auto* binHeader = bytes.data() + 20 + jsonLength;
        const size_t binLength = U32(binHeader);
        Require(U32(binHeader + 4) == 0x004e4942 && binLength % 4 == 0 && binLength == bytes.size() - 28 - jsonLength);
        failure = LoadError::Json;
        const auto json = GltfJson::Parser(std::string_view(
            reinterpret_cast<const char*>(bytes.data() + 20), jsonLength)).Parse();
        Require(json.kind == GltfJson::Value::Object);
        failure = LoadError::Geometry;
        auto model = Decoder(JsonObject(&json), binHeader + 8, binLength).Decode();
        output = std::move(model);
        if (error) *error = LoadError::None;
        return true;
    } catch (const std::bad_alloc&) {
        failure = LoadError::Memory;
    } catch (...) {
    }
    if (error) *error = failure;
    return false;
}

XMMATRIX World(const Model& model, float x, float y, int facing) noexcept
{
    const float height = model.high.y - model.low.y;
    const float horizontal = std::max(model.high.x - model.low.x, model.high.z - model.low.z);
    const float scale = model.modelHeight / std::max(height, horizontal);
    return XMMatrixTranslation(-(.5f * (model.high.x + model.low.x)), -model.low.y,
        -(.5f * (model.high.z + model.low.z))) * XMMatrixScaling(scale, scale, scale) *
        XMMatrixRotationY(model.facingYaw - (facing < 0 ? -.63f : .63f)) * XMMatrixTranslation(x,y,-.69f);
}
}




