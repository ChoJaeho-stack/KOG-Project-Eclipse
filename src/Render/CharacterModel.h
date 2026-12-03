#pragma once
#include "SkeletalAnimation.h"
#include <filesystem>
#include <vector>

namespace Character3D {
struct Vertex { DirectX::XMFLOAT3 position, normal; DirectX::XMFLOAT2 uv; DirectX::XMUINT4 joints; DirectX::XMFLOAT4 weights; };
struct Material {
    DirectX::XMFLOAT4 color{1,1,1,1};
    int image = -1;
    float unlit = 0, cutoff = -1, metallic = 1, roughness = 1, skin = 0;
};
struct Mesh { unsigned first, count, material; };
struct Image { std::vector<unsigned char> bytes; bool png; };
struct Model {
    std::vector<Vertex> vertices;
    std::vector<unsigned> indices;
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<Image> images;
    DirectX::XMFLOAT3 low{}, high{};
    Rig rig;
    float modelHeight=1.70f, facingYaw=DirectX::XM_PI;
};
enum class LoadError { None, Missing, Read, FileSize, InvalidGlb, Json, Geometry, Texture, Graphics, Memory };
bool LoadModel(const std::filesystem::path& path, Model& output, LoadError* error = nullptr) noexcept;
DirectX::XMMATRIX World(const Model& model, float x, float y, int facing) noexcept;
}


