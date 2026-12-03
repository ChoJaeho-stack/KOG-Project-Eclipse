#include "PngTexture.h"

#include <wincodec.h>
#include <array>
#include <algorithm>
#include <limits>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {
struct ComApartment {
    HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComApartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};

struct LocalFile {
    HANDLE handle;
    ~LocalFile() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
};

constexpr DWORD MaxEncodedBytes = 32u * 1024 * 1024;

bool ReadSnapshot(const std::filesystem::path& path, std::vector<unsigned char>& encoded)
{
    const LocalFile file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    if (file.handle == INVALID_HANDLE_VALUE || GetFileType(file.handle) != FILE_TYPE_DISK) return false;
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(file.handle, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        info.nFileSizeHigh != 0 || info.nFileSizeLow < 33 || info.nFileSizeLow > MaxEncodedBytes) return false;
    encoded.resize(info.nFileSizeLow);
    DWORD received = 0;
    return ReadFile(file.handle, encoded.data(), info.nFileSizeLow, &received, nullptr) &&
        received == info.nFileSizeLow;
}

bool MatchesAtlasPng(const std::vector<unsigned char>& bytes, UINT width, UINT height)
{
    constexpr std::array<unsigned char, 16> prefix{137, 80, 78, 71, 13, 10, 26, 10,
        0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    const auto be32 = [&](std::size_t offset) {
        UINT value = 0;
        for (std::size_t i = 0; i < 4; ++i) value = (value << 8) | bytes[offset + i];
        return value;
    };
    if (!std::equal(prefix.begin(), prefix.end(), bytes.begin()) || be32(16) != width || be32(20) != height ||
        bytes[24] != 8 || (bytes[25] != 2 && bytes[25] != 6) || bytes[26] || bytes[27] || bytes[28]) return false;
    // Generated atlases contain only pixel data. Reject optional compressed metadata before invoking the codec.
    bool sawData = false;
    for (std::size_t offset = 33; bytes.size() - offset >= 12;) {
        const auto length = be32(offset);
        if (length > bytes.size() - offset - 12) return false;
        const auto* type = bytes.data() + offset + 4;
        if (std::equal(type, type + 4, "IEND")) return sawData && length == 0 && bytes.size() - offset == 12;
        if (!std::equal(type, type + 4, "IDAT")) return false;
        sawData |= length != 0;
        offset += 12 + length;
    }
    return false;
}
}

bool LoadPngTexture(ID3D11Device* device, const std::filesystem::path& path, UINT width, UINT height,
    ComPtr<ID3D11ShaderResourceView>& output)
{
    if (!device || !width || !height || width > 4096 || height > 4096) return false;
    const auto stride = static_cast<std::size_t>(width) * 4;
    const auto decodedBytes = stride * height;
    if (decodedBytes > 64ull * 1024 * 1024 || decodedBytes > (std::numeric_limits<UINT>::max)()) return false;
    // Inspect the same bounded bytes that will be decoded. The stream borrows this storage.
    std::vector<unsigned char> encoded;
    if (!ReadSnapshot(path, encoded) || !MatchesAtlasPng(encoded, width, height)) return false;
    ComApartment apartment;
    if (FAILED(apartment.result) && apartment.result != RPC_E_CHANGED_MODE) return false;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(CoCreateInstance(CLSID_WICPngDecoder, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&decoder)))) return false;
    ComPtr<IWICStream> stream;
    if (FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(encoded.data(), static_cast<DWORD>(encoded.size()))) ||
        FAILED(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand))) return false;
    ComPtr<IWICBitmapFrameDecode> frame;
    UINT w = 0, h = 0, count = 0;
    if (FAILED(decoder->GetFrameCount(&count)) || count != 1 || FAILED(decoder->GetFrame(0, &frame)) ||
        FAILED(frame->GetSize(&w, &h)) || w != width || h != height) return false;
    ComPtr<IWICFormatConverter> pixels;
    if (FAILED(factory->CreateFormatConverter(&pixels)) ||
        FAILED(pixels->Initialize(frame.Get(), GUID_WICPixelFormat32bppPRGBA, WICBitmapDitherTypeNone,
            nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    std::vector<unsigned char> data(decodedBytes);
    if (FAILED(pixels->CopyPixels(nullptr, static_cast<UINT>(stride), static_cast<UINT>(data.size()), data.data()))) return false;

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = w;
    desc.Height = h;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA initial{data.data(), static_cast<UINT>(stride), 0};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    if (FAILED(device->CreateTexture2D(&desc, &initial, &texture)) ||
        FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &view))) return false;
    output = view;
    return true;
}
