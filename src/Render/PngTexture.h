#pragma once

#include <d3d11.h>
#include <wrl/client.h>
#include <filesystem>

// Decode a bounded local PNG into an immutable premultiplied RGBA texture.
bool LoadPngTexture(ID3D11Device* device, const std::filesystem::path& path, UINT width, UINT height,
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& output);
