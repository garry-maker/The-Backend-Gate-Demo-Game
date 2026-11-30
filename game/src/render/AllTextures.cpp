#include "AllTextures.h"

#include <d3d11.h>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace gc {
namespace {

constexpr UINT kTileSize = 64;
constexpr UINT kMaterialCount = 5;

uint8_t ClampByte(int value) {
    return static_cast<uint8_t>(std::clamp(value, 0, 255));
}

uint32_t HashPixel(UINT x, UINT y, UINT material) {
    uint32_t value = x * 0x9e3779b9u + y * 0x85ebca6bu + material * 0xc2b2ae35u;
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    return value;
}

} // namespace

bool CreateAllTextures(ID3D11Device* device, ID3D11ShaderResourceView** textureView) {
    if (!device || !textureView) return false;
    *textureView = nullptr;

    const UINT width = kTileSize * kMaterialCount;
    std::vector<uint32_t> pixels(width * kTileSize);
    for (UINT material = 0; material < kMaterialCount; ++material) {
        for (UINT y = 0; y < kTileSize; ++y) {
            for (UINT x = 0; x < kTileSize; ++x) {
                const uint32_t noise = HashPixel(x / 2, y / 2, material);
                int shade = 176 + static_cast<int>(noise & 31u);
                const bool mortar = (x % 16u < 2u) ||
                    ((y + ((x / 16u) % 2u) * 8u) % 16u < 2u);
                if (material == 4) {
                    shade = 238 + static_cast<int>((noise >> 2) & 7u);
                    if (x % 32u < 2u || y % 32u < 2u) shade = 204;
                } else if (mortar) {
                    shade -= 62;
                }

                if (material == 1) {
                    if ((x + y * 3u + (noise & 7u)) % 29u < 2u) shade -= 45;
                } else if (material == 2) {
                    if (x % 16u < 2u || y % 16u < 2u) shade -= 50;
                    if ((x % 16u == 4u || x % 16u == 12u) &&
                        (y % 16u == 4u || y % 16u == 12u)) shade += 35;
                } else if (material == 3) {
                    const bool flameShape =
                        (y < 20u && x > 26u && x < 38u) ||
                        (y >= 20u && y < 46u && x > 19u && x < 45u);
                    shade = flameShape
                        ? 184 + static_cast<int>((noise >> 4) & 55u)
                        : 72 + static_cast<int>((noise >> 5) & 23u);
                }

                const uint8_t channel = ClampByte(shade);
                pixels[y * width + material * kTileSize + x] =
                    (255u << 24) | (static_cast<uint32_t>(channel) << 16) |
                    (static_cast<uint32_t>(channel) << 8) | channel;
            }
        }
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = kTileSize;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = pixels.data();
    data.SysMemPitch = width * sizeof(uint32_t);
    ID3D11Texture2D* texture = nullptr;
    if (FAILED(device->CreateTexture2D(&desc, &data, &texture))) return false;

    const HRESULT result = device->CreateShaderResourceView(texture, nullptr, textureView);
    texture->Release();
    return SUCCEEDED(result);
}

} // namespace gc
