#include "GameRenderer.h"
#include "render/AllTextures.h"
#include "render/Shader.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

namespace gc {
namespace {

struct Vertex {
    float x, y, z;
    float r, g, b, a;
    float material;
};

} // namespace

struct VertexBufferData {
    std::vector<Vertex> scene;
    std::vector<Vertex> overlay;
};

namespace {

struct MatrixBuffer {
    float matrix[16];
    float elapsedTime;
    float padding[3];
};

constexpr size_t kMaxVertices = 131072;

const char* kShader = R"HLSL(
cbuffer Transform : register(b0) {
    row_major float4x4 viewProjection;
    float elapsedTime;
    float3 transformPadding;
};

struct VSInput {
    float3 position : POSITION;
    float4 color : COLOR0;
    float material : TEXCOORD0;
};

struct PSInput {
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float3 worldPosition : TEXCOORD0;
    nointerpolation float material : TEXCOORD1;
};

PSInput VSMain(VSInput input) {
    PSInput output;
    output.position = mul(float4(input.position, 1.0f), viewProjection);
    output.color = input.color;
    output.worldPosition = input.position;
    output.material = input.material;
    return output;
}

Texture2D materialAtlas : register(t1);
Texture2D endDemoImage : register(t2);
Texture2D savePreviewImage : register(t3);
Texture2D discordIcon : register(t4);
Texture2D youtubeIcon : register(t5);
SamplerState materialSampler : register(s1);

float4 PSMain(PSInput input) : SV_TARGET {
    if (input.material < -4.5f) {
        return youtubeIcon.Sample(materialSampler, input.color.rg);
    }
    if (input.material < -3.5f) {
        return discordIcon.Sample(materialSampler, input.color.rg);
    }
    if (input.material < -2.5f) {
        return savePreviewImage.Sample(materialSampler, input.color.rg);
    }
    if (input.material < -1.5f) {
        return endDemoImage.Sample(materialSampler, input.color.rg);
    }
    if (input.material < 0.0f) return input.color;
    float tile = min(4.0f, floor(input.material + 0.5f));
    float2 localUv = frac(float2(input.worldPosition.x * 0.37f +
                                 input.worldPosition.z * 0.19f,
                                 input.worldPosition.y * 0.43f +
                                 input.worldPosition.z * 0.11f));
    float2 atlasUv = float2((tile + 0.5f + (localUv.x - 0.5f) * 0.96f) * 0.2f,
                            0.5f / 64.0f + localUv.y * (63.0f / 64.0f));
    float3 texel = materialAtlas.Sample(materialSampler, atlasUv).rgb;
    float3 color = input.color.rgb * texel;
    if (tile > 2.5f && tile < 3.5f) {
        color *= 1.18f + 0.12f * sin(elapsedTime * 9.0f + input.worldPosition.x * 2.0f);
    }
    return float4(saturate(color), input.color.a);
}

Texture2D pixelScene : register(t0);
SamplerState pixelSampler : register(s0);

struct UpscaleInput {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

UpscaleInput UpscaleVS(uint vertexId : SV_VertexID) {
    const float2 positions[3] = {
        float2(-1.0f, -1.0f), float2(-1.0f, 3.0f), float2(3.0f, -1.0f)
    };
    const float2 coordinates[3] = {
        float2(0.0f, 1.0f), float2(0.0f, -1.0f), float2(2.0f, 1.0f)
    };
    UpscaleInput output;
    output.position = float4(positions[vertexId], 0.0f, 1.0f);
    output.uv = coordinates[vertexId];
    return output;
}

float4 UpscalePS(UpscaleInput input) : SV_TARGET {
    return pixelScene.Sample(pixelSampler, input.uv);
}
)HLSL";

using Vertices = std::vector<Vertex>;

void AddTriangle(Vertices& out, const Vec3& a, const Vec3& b, const Vec3& c,
                 float r, float g, float blue, float alpha = 1.0f,
                 float material = -1.0f) {
    if (out.size() + 3 > kMaxVertices) return;
    out.push_back({a.x, a.y, a.z, r, g, blue, alpha, material});
    out.push_back({b.x, b.y, b.z, r, g, blue, alpha, material});
    out.push_back({c.x, c.y, c.z, r, g, blue, alpha, material});
}

void AddQuad(Vertices& out, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
             float r, float g, float blue, float alpha = 1.0f,
             float material = -1.0f) {
    if (out.size() + 6 > kMaxVertices) return;
    AddTriangle(out, a, b, c, r, g, blue, alpha, material);
    AddTriangle(out, a, c, d, r, g, blue, alpha, material);
}

void AddBox(Vertices& out, float x0, float y0, float z0,
            float x1, float y1, float z1, float r, float g, float blue,
            float material = -1.0f) {
    const Vec3 p000{x0, y0, z0}, p001{x0, y0, z1};
    const Vec3 p010{x0, y1, z0}, p011{x0, y1, z1};
    const Vec3 p100{x1, y0, z0}, p101{x1, y0, z1};
    const Vec3 p110{x1, y1, z0}, p111{x1, y1, z1};
    AddQuad(out, p000, p100, p110, p010, r * 0.68f, g * 0.68f, blue * 0.68f, 1.0f, material);
    AddQuad(out, p001, p011, p111, p101, r, g, blue, 1.0f, material);
    AddQuad(out, p000, p010, p011, p001, r * 0.82f, g * 0.82f, blue * 0.82f, 1.0f, material);
    AddQuad(out, p100, p101, p111, p110, r * 0.78f, g * 0.78f, blue * 0.78f, 1.0f, material);
    AddQuad(out, p010, p110, p111, p011, r * 1.12f, g * 1.12f, blue * 1.12f, 1.0f, material);
    AddQuad(out, p000, p001, p101, p100, r * 0.55f, g * 0.55f, blue * 0.55f, 1.0f, material);
}

Vec3 WallPoint(const MapWall& wall, float x, float y, float z) {
    const float yaw = wall.yawDegrees * 0.0174532925f;
    const float cosine = std::cos(yaw);
    const float sine = std::sin(yaw);
    return {
        wall.position.x + x * cosine - z * sine,
        wall.position.y + y,
        wall.position.z + x * sine + z * cosine
    };
}

void AddWallBrush(Vertices& out, const MapWall& wall) {
    const float halfWidth = wall.size.x * 0.5f;
    const float halfDepth = wall.size.z * 0.5f;
    const float height = wall.size.y;
    const bool hellTexture = wall.texture == "hell_flesh_tiles" ||
                             wall.texture == "doom_hell_brick";
    const bool metalTexture = wall.texture == "uac_metal_plating" ||
                              wall.texture == "doom_tech";
    const float material = metalTexture ? 2.0f : hellTexture ? 1.0f : 0.0f;
    float r = 0.24f, g = 0.32f, blue = 0.52f;
    if (hellTexture) {
        r = 0.48f; g = 0.14f; blue = 0.13f;
    } else if (metalTexture) {
        r = 0.28f; g = 0.38f; blue = 0.49f;
    }

    const Vec3 p000 = WallPoint(wall, -halfWidth, 0.0f, -halfDepth);
    const Vec3 p001 = WallPoint(wall, -halfWidth, 0.0f, halfDepth);
    const Vec3 p010 = WallPoint(wall, -halfWidth, height, -halfDepth);
    const Vec3 p011 = WallPoint(wall, -halfWidth, height, halfDepth);
    const Vec3 p100 = WallPoint(wall, halfWidth, 0.0f, -halfDepth);
    const Vec3 p101 = WallPoint(wall, halfWidth, 0.0f, halfDepth);
    const Vec3 p110 = WallPoint(wall, halfWidth, height, -halfDepth);
    const Vec3 p111 = WallPoint(wall, halfWidth, height, halfDepth);
    AddQuad(out, p000, p100, p110, p010, r * 0.72f, g * 0.72f, blue * 0.72f, 1.0f, material);
    AddQuad(out, p001, p011, p111, p101, r, g, blue, 1.0f, material);
    AddQuad(out, p000, p010, p011, p001, r * 0.82f, g * 0.82f, blue * 0.82f, 1.0f, material);
    AddQuad(out, p100, p101, p111, p110, r * 0.78f, g * 0.78f, blue * 0.78f, 1.0f, material);
    AddQuad(out, p010, p110, p111, p011, r * 1.12f, g * 1.12f, blue * 1.12f, 1.0f, material);
    AddQuad(out, p000, p001, p101, p100, r * 0.55f, g * 0.55f, blue * 0.55f, 1.0f, material);
}

void PushRect(Vertices& out, float x0, float y0, float x1, float y1,
              float r, float g, float b, float a = 1.0f) {
    AddQuad(out, {x0, y0, 0.0f}, {x0, y1, 0.0f},
            {x1, y1, 0.0f}, {x1, y0, 0.0f}, r, g, b, a);
}

void PushTexturedQuad(Vertices& out, float x0, float y0, float x1, float y1,
                      float material) {
    if (out.size() + 6 > kMaxVertices) return;
    const Vertex bottomLeft{x0, y0, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, material};
    const Vertex topLeft{x0, y1, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, material};
    const Vertex topRight{x1, y1, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, material};
    const Vertex bottomRight{x1, y0, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, material};
    out.insert(out.end(), {bottomLeft, topLeft, topRight,
                           bottomLeft, topRight, bottomRight});
}

void PushImageQuad(Vertices& out, float x0, float y0, float x1, float y1) {
    PushTexturedQuad(out, x0, y0, x1, y1, -2.0f);
}

void MultiplyMatrix(const float* a, const float* b, float* result) {
    float temp[16]{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            for (int k = 0; k < 4; ++k) {
                temp[row * 4 + column] += a[row * 4 + k] * b[k * 4 + column];
            }
        }
    }
    std::memcpy(result, temp, sizeof(temp));
}

void MakeViewProjection(const Vec3& position, float yaw, float pitch,
                        float aspect, float* result) {
    const float sinYaw = std::sin(yaw);
    const float cosYaw = std::cos(yaw);
    const float sinPitch = std::sin(pitch);
    const float cosPitch = std::cos(pitch);
    const float rightX = cosYaw;
    const float rightZ = -sinYaw;
    const float upX = -sinYaw * sinPitch;
    const float upY = cosPitch;
    const float upZ = -cosYaw * sinPitch;
    const float forwardX = sinYaw * cosPitch;
    const float forwardY = sinPitch;
    const float forwardZ = cosYaw * cosPitch;

    const float view[16] = {
        rightX, upX, forwardX, 0.0f,
        0.0f,   upY, forwardY, 0.0f,
        rightZ, upZ, forwardZ, 0.0f,
        -(position.x * rightX + position.z * rightZ),
        -(position.x * upX + position.y * upY + position.z * upZ),
        -(position.x * forwardX + position.y * forwardY + position.z * forwardZ),
        1.0f
    };

    const float nearPlane = 0.1f;
    const float farPlane = 100.0f;
    const float yScale = 1.0f / std::tan(3.14159265f / 6.0f);
    const float projection[16] = {
        yScale / aspect, 0.0f, 0.0f, 0.0f,
        0.0f, yScale, 0.0f, 0.0f,
        0.0f, 0.0f, farPlane / (farPlane - nearPlane), 1.0f,
        0.0f, 0.0f, -nearPlane * farPlane / (farPlane - nearPlane), 0.0f
    };
    MultiplyMatrix(view, projection, result);
}

const uint8_t* GlyphRows(char c) {
    static const uint8_t blank[7]{};
    static const uint8_t rows[37][7] = {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
        {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}, {0,0,4,0,0,4,0}
    };
    if (c >= 'A' && c <= 'Z') return rows[c - 'A'];
    if (c >= '0' && c <= '9') return rows[26 + c - '0'];
    if (c == ':') return rows[36];
    if (c == ',') {
        static const uint8_t comma[7] = {0,0,0,0,0,4,8};
        return comma;
    }
    if (c == '-') {
        static const uint8_t dash[7] = {0,0,0,31,0,0,0};
        return dash;
    }
    return blank;
}

void AddText(Vertices& out, const char* text, float x, float y, float scale,
             float r, float g, float b, float verticalScale = 1.0f) {
    const float rowHeight = scale * verticalScale;
    for (const char* cursor = text; *cursor; ++cursor) {
        const uint8_t* rows = GlyphRows(*cursor);
        for (int row = 0; row < 7; ++row) {
            for (int column = 0; column < 5; ++column) {
                if ((rows[row] & (1u << (4 - column))) != 0) {
                    float x0 = x + column * scale;
                    float y1 = y - row * rowHeight;
                    PushRect(out, x0, y1 - rowHeight, x0 + scale * 0.82f, y1,
                             r, g, b);
                }
            }
        }
        x += scale * 6.0f;
    }
}

void AddMenuText(Vertices& out, const char* text, float x, float y, float scale,
                 float r, float g, float b) {
    AddText(out, text, x, y, scale, r, g, b, 320.0f / 180.0f);
}

void AddPixelSprite(Vertices& out, const char* const* rows, int rowCount,
                    float x, float top, float cellWidth, float cellHeight) {
    for (int row = 0; row < rowCount; ++row) {
        const int columns = static_cast<int>(std::strlen(rows[row]));
        for (int column = 0; column < columns; ++column) {
            float r = 0.0f, g = 0.0f, b = 0.0f;
            switch (rows[row][column]) {
                case 'S': r = 0.72f; g = 0.78f; b = 0.84f; break;
                case 'H': r = 0.30f; g = 0.12f; b = 0.06f; break;
                case 'G': r = 0.78f; g = 0.40f; b = 0.10f; break;
                case 'D': r = 0.10f; g = 0.08f; b = 0.10f; break;
                case 'P': r = 0.30f; g = 0.14f; b = 0.43f; break;
                case 'V': r = 0.61f; g = 0.34f; b = 0.78f; break;
                case 'R': r = 0.95f; g = 0.10f; b = 0.08f; break;
                case 'B': r = 0.12f; g = 0.25f; b = 0.54f; break;
                case 'W': r = 0.78f; g = 0.80f; b = 0.82f; break;
                case 'C': r = 0.23f; g = 0.66f; b = 0.74f; break;
                case 'O': r = 1.0f; g = 0.37f; b = 0.06f; break;
                default: continue;
            }
            const float x0 = x + column * cellWidth;
            const float y1 = top - row * cellHeight;
            PushRect(out, x0, y1 - cellHeight, x0 + cellWidth, y1, r, g, b);
        }
    }
}

void AddPixelBillboard(Vertices& out, const Vec3& base, float yaw,
                       const char* const* rows, int rowCount,
                       float width, float height) {
    const int columns = static_cast<int>(std::strlen(rows[0]));
    const float rightX = std::cos(yaw);
    const float rightZ = -std::sin(yaw);
    const float frontX = -std::sin(yaw);
    const float frontZ = -std::cos(yaw);
    const float cellWidth = width / columns;
    const float cellHeight = height / rowCount;

    for (int row = 0; row < rowCount; ++row) {
        for (int column = 0; column < columns; ++column) {
            float r = 0.0f, g = 0.0f, b = 0.0f;
            switch (rows[row][column]) {
                case 'D': r = 0.025f; g = 0.018f; b = 0.035f; break;
                case 'P': r = 0.075f; g = 0.045f; b = 0.10f; break;
                case 'R': r = 0.92f; g = 0.08f; b = 0.035f; break;
                case 'V': r = 0.16f; g = 0.10f; b = 0.20f; break;
                case 'B': r = 0.08f; g = 0.20f; b = 0.58f; break;
                case 'C': r = 0.30f; g = 0.54f; b = 0.72f; break;
                case 'O': r = 1.0f; g = 0.37f; b = 0.06f; break;
                case 'W': r = 0.72f; g = 0.67f; b = 0.55f; break;
                default: continue;
            }
            const float leftOffset = (column - columns * 0.5f) * cellWidth;
            const float rightOffset = leftOffset + cellWidth;
            const float bottom = base.y + (rowCount - row - 1) * cellHeight;
            const float top = bottom + cellHeight;
            const float depth = 0.025f;
            const Vec3 a{base.x + rightX * leftOffset + frontX * depth,
                         bottom, base.z + rightZ * leftOffset + frontZ * depth};
            const Vec3 b0{base.x + rightX * rightOffset + frontX * depth,
                          bottom, base.z + rightZ * rightOffset + frontZ * depth};
            const Vec3 c{b0.x, top, b0.z};
            const Vec3 d{a.x, top, a.z};
            AddQuad(out, a, b0, c, d, r, g, b);
        }
    }
}

} // namespace

bool GameRenderer::Initialize(ID3D11Device* device, ID3D11DeviceContext* context,
                              ID3D11RenderTargetView* renderTarget, int width, int height) {
    m_device = device;
    m_context = context;
    m_renderTarget = renderTarget;
    m_width = width;
    m_height = height;
    m_vertices = new VertexBufferData();
    if (!m_device || !m_context || !m_renderTarget ||
        !CreatePipeline() || !CreatePixelTarget() ||
        !CreateDepthBuffer(m_renderWidth, m_renderHeight) ||
        !CreateAllTextures(m_device, &m_materialTexture) ||
        !CreateEndDemoTexture() ||
        !CreateTextureFromFile(L"assets\\ui\\discord.png", &m_discordIconTexture) ||
        !CreateTextureFromFile(L"assets\\ui\\youtube.png", &m_youtubeIconTexture) ||
        !CreateSavePreviewTexture()) {
        Shutdown();
        return false;
    }
    return true;
}

GameRenderer::~GameRenderer() {
    Shutdown();
}

bool GameRenderer::CreatePipeline() {
    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    if (!CompileShader(kShader, "GameShader", "VSMain", "vs_4_0", &vsBlob) ||
        !CompileShader(kShader, "GameShader", "PSMain", "ps_4_0", &psBlob)) {
        if (vsBlob) vsBlob->Release();
        if (psBlob) psBlob->Release();
        return false;
    }

    HRESULT hr = m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(),
                                               nullptr, &m_vertexShader);
    if (SUCCEEDED(hr)) {
        hr = m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(),
                                         nullptr, &m_pixelShader);
    }
    D3D11_INPUT_ELEMENT_DESC elements[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0}
    };
    if (SUCCEEDED(hr)) {
        hr = m_device->CreateInputLayout(elements, 3, vsBlob->GetBufferPointer(),
                                         vsBlob->GetBufferSize(), &m_inputLayout);
    }
    vsBlob->Release();
    psBlob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* upscaleVsBlob = nullptr;
    ID3DBlob* upscalePsBlob = nullptr;
    if (!CompileShader(kShader, "PixelUpscaleShader", "UpscaleVS", "vs_4_0", &upscaleVsBlob) ||
        !CompileShader(kShader, "PixelUpscaleShader", "UpscalePS", "ps_4_0", &upscalePsBlob)) {
        if (upscaleVsBlob) upscaleVsBlob->Release();
        if (upscalePsBlob) upscalePsBlob->Release();
        return false;
    }
    hr = m_device->CreateVertexShader(upscaleVsBlob->GetBufferPointer(),
                                      upscaleVsBlob->GetBufferSize(), nullptr,
                                      &m_upscaleVertexShader);
    if (SUCCEEDED(hr)) {
        hr = m_device->CreatePixelShader(upscalePsBlob->GetBufferPointer(),
                                         upscalePsBlob->GetBufferSize(), nullptr,
                                         &m_upscalePixelShader);
    }
    upscaleVsBlob->Release();
    upscalePsBlob->Release();
    if (FAILED(hr)) return false;

    D3D11_BUFFER_DESC bufferDesc{};
    bufferDesc.ByteWidth = static_cast<UINT>(sizeof(Vertex) * kMaxVertices);
    bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
    bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&bufferDesc, nullptr, &m_vertexBuffer))) return false;

    bufferDesc = {};
    bufferDesc.ByteWidth = sizeof(MatrixBuffer);
    bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
    bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&bufferDesc, nullptr, &m_constantBuffer))) return false;

    D3D11_DEPTH_STENCIL_DESC depthDesc{};
    depthDesc.DepthEnable = TRUE;
    depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    depthDesc.DepthFunc = D3D11_COMPARISON_LESS;
    if (FAILED(m_device->CreateDepthStencilState(&depthDesc, &m_depthEnabled))) return false;
    depthDesc.DepthEnable = FALSE;
    depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    if (FAILED(m_device->CreateDepthStencilState(&depthDesc, &m_depthDisabled))) return false;

    D3D11_BLEND_DESC blendDesc{};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&blendDesc, &m_blendState))) return false;

    D3D11_RASTERIZER_DESC rasterizerDesc{};
    rasterizerDesc.FillMode = D3D11_FILL_SOLID;
    rasterizerDesc.CullMode = D3D11_CULL_NONE;
    rasterizerDesc.DepthClipEnable = TRUE;
    if (FAILED(m_device->CreateRasterizerState(&rasterizerDesc, &m_rasterizerState))) return false;

    D3D11_SAMPLER_DESC samplerDesc{};
    samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&samplerDesc, &m_pixelSampler))) return false;
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    return SUCCEEDED(m_device->CreateSamplerState(&samplerDesc, &m_materialSampler));
}

bool GameRenderer::CreateEndDemoTexture() {
    return CreateTextureFromFile(L"assets\\end_demo_cat.jpg", &m_endDemoTexture);
}

bool GameRenderer::CreateTextureFromFile(
    const wchar_t* path, ID3D11ShaderResourceView** textureView) {
    if (!path || !textureView) return false;
    *textureView = nullptr;
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(comResult) && comResult != RPC_E_CHANGED_MODE) return false;
    struct ComUninitialize {
        bool active;
        ~ComUninitialize() {
            if (active) CoUninitialize();
        }
    } comUninitialize{SUCCEEDED(comResult)};

    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf())))) return false;

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(
            path, nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnLoad, decoder.GetAddressOf()))) return false;

    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.GetAddressOf()))) return false;
    UINT width = 0;
    UINT height = 0;
    if (FAILED(frame->GetSize(&width, &height)) ||
        width == 0 || height == 0 || width > 4096 || height > 4096) return false;

    Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(converter.GetAddressOf())) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeCustom))) return false;

    const UINT stride = width * 4;
    const UINT bufferSize = stride * height;
    std::vector<BYTE> pixels(bufferSize);
    if (FAILED(converter->CopyPixels(nullptr, stride, bufferSize, pixels.data()))) {
        return false;
    }

    D3D11_TEXTURE2D_DESC textureDesc{};
    textureDesc.Width = width;
    textureDesc.Height = height;
    textureDesc.MipLevels = 1;
    textureDesc.ArraySize = 1;
    textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    textureDesc.SampleDesc.Count = 1;
    textureDesc.Usage = D3D11_USAGE_DEFAULT;
    textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA initialData{};
    initialData.pSysMem = pixels.data();
    initialData.SysMemPitch = stride;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    if (FAILED(m_device->CreateTexture2D(&textureDesc, &initialData,
                                         texture.GetAddressOf()))) return false;
    return SUCCEEDED(m_device->CreateShaderResourceView(
        texture.Get(), nullptr, textureView));
}

bool GameRenderer::CreateSavePreviewTexture() {
    const DWORD attributes = GetFileAttributesW(
        L"assets\\saves\\autosave_preview.bmp");
    if (attributes == INVALID_FILE_ATTRIBUTES) return true;
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return false;
    return CreateTextureFromFile(L"assets\\saves\\autosave_preview.bmp",
                                 &m_savePreviewTexture);
}

bool GameRenderer::CreatePixelTarget() {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(m_renderWidth);
    desc.Height = static_cast<UINT>(m_renderHeight);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &m_pixelTexture))) return false;
    if (FAILED(m_device->CreateRenderTargetView(m_pixelTexture, nullptr, &m_pixelRenderTarget))) return false;
    return SUCCEEDED(m_device->CreateShaderResourceView(m_pixelTexture, nullptr,
                                                        &m_pixelShaderResource));
}

bool GameRenderer::CreateDepthBuffer(int width, int height) {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(width);
    desc.Height = static_cast<UINT>(height);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &m_depthTexture))) return false;
    return SUCCEEDED(m_device->CreateDepthStencilView(m_depthTexture, nullptr, &m_depthView));
}

void GameRenderer::Shutdown() {
    if (m_rasterizerState) { m_rasterizerState->Release(); m_rasterizerState = nullptr; }
    if (m_materialSampler) { m_materialSampler->Release(); m_materialSampler = nullptr; }
    if (m_youtubeIconTexture) { m_youtubeIconTexture->Release(); m_youtubeIconTexture = nullptr; }
    if (m_discordIconTexture) { m_discordIconTexture->Release(); m_discordIconTexture = nullptr; }
    if (m_savePreviewTexture) { m_savePreviewTexture->Release(); m_savePreviewTexture = nullptr; }
    if (m_endDemoTexture) { m_endDemoTexture->Release(); m_endDemoTexture = nullptr; }
    if (m_materialTexture) { m_materialTexture->Release(); m_materialTexture = nullptr; }
    if (m_pixelSampler) { m_pixelSampler->Release(); m_pixelSampler = nullptr; }
    if (m_pixelShaderResource) { m_pixelShaderResource->Release(); m_pixelShaderResource = nullptr; }
    if (m_pixelRenderTarget) { m_pixelRenderTarget->Release(); m_pixelRenderTarget = nullptr; }
    if (m_pixelTexture) { m_pixelTexture->Release(); m_pixelTexture = nullptr; }
    if (m_blendState) { m_blendState->Release(); m_blendState = nullptr; }
    if (m_depthDisabled) { m_depthDisabled->Release(); m_depthDisabled = nullptr; }
    if (m_depthEnabled) { m_depthEnabled->Release(); m_depthEnabled = nullptr; }
    if (m_depthView) { m_depthView->Release(); m_depthView = nullptr; }
    if (m_depthTexture) { m_depthTexture->Release(); m_depthTexture = nullptr; }
    if (m_constantBuffer) { m_constantBuffer->Release(); m_constantBuffer = nullptr; }
    if (m_vertexBuffer) { m_vertexBuffer->Release(); m_vertexBuffer = nullptr; }
    if (m_inputLayout) { m_inputLayout->Release(); m_inputLayout = nullptr; }
    if (m_upscalePixelShader) { m_upscalePixelShader->Release(); m_upscalePixelShader = nullptr; }
    if (m_upscaleVertexShader) { m_upscaleVertexShader->Release(); m_upscaleVertexShader = nullptr; }
    if (m_pixelShader) { m_pixelShader->Release(); m_pixelShader = nullptr; }
    if (m_vertexShader) { m_vertexShader->Release(); m_vertexShader = nullptr; }
    delete m_vertices;
    m_vertices = nullptr;
    m_context = nullptr;
    m_device = nullptr;
    m_renderTarget = nullptr;
}

bool GameRenderer::ReloadSavePreview() {
    if (m_savePreviewTexture) {
        m_savePreviewTexture->Release();
        m_savePreviewTexture = nullptr;
    }
    return CreateSavePreviewTexture();
}

void GameRenderer::ResizeTarget(ID3D11RenderTargetView* renderTarget,
                                int width, int height) {
    if (!renderTarget || width <= 0 || height <= 0) return;
    m_renderTarget = renderTarget;
    m_width = width;
    m_height = height;
}

void GameRenderer::BuildScene(const GameRenderState& state) {
    auto& vertices = m_vertices->scene;
    vertices.clear();
    vertices.reserve(10000);

    const float pulse = 0.5f + 0.5f * std::sin(state.elapsedTime * 2.0f);
    const int theme = (state.level - 1) % 3;
    float floorR = theme == 1 ? 0.20f : theme == 2 ? 0.12f : 0.18f;
    float floorG = theme == 1 ? 0.08f : theme == 2 ? 0.18f : 0.16f;
    float floorB = theme == 1 ? 0.09f : theme == 2 ? 0.23f : 0.19f;
    float floorMaterial = 0.0f;
    const MapBounds bounds = state.world ? state.world->GetBounds() : MapBounds{};
    float ceilingY = 5.0f;
    if (state.world) {
        const std::string& floorTexture = state.world->GetFloorTexture();
        if (floorTexture == "hell_flesh_tiles") {
            floorR = 0.23f; floorG = 0.07f; floorB = 0.08f;
            floorMaterial = 1.0f;
        } else if (floorTexture == "doom_hell_brick") {
            floorR = 0.31f; floorG = 0.10f; floorB = 0.12f;
            floorMaterial = 1.0f;
        } else if (floorTexture == "uac_metal_plating") {
            floorR = 0.10f; floorG = 0.17f; floorB = 0.23f;
            floorMaterial = 2.0f;
        } else if (floorTexture == "doom_tech") {
            floorR = 0.11f; floorG = 0.16f; floorB = 0.22f;
            floorMaterial = 2.0f;
        }
        for (const auto& wall : state.world->GetWalls()) {
            ceilingY = std::max(ceilingY, wall.position.y + wall.size.y);
        }
    }
    ceilingY += 0.05f;
    if (!state.world || state.world->HasGroundPlane()) {
        AddQuad(vertices, {bounds.minX, 0.0f, bounds.minZ}, {bounds.maxX, 0.0f, bounds.minZ},
                {bounds.maxX, 0.0f, bounds.maxZ}, {bounds.minX, 0.0f, bounds.maxZ},
                floorR, floorG, floorB, 1.0f, floorMaterial);
        const float firstGridX = std::ceil(bounds.minX / 2.0f) * 2.0f;
        const float firstGridZ = std::ceil(bounds.minZ / 2.0f) * 2.0f;
        for (float x = firstGridX; x <= bounds.maxX; x += 2.0f) {
            AddQuad(vertices, {x, 0.012f, bounds.minZ},
                    {x + 0.025f, 0.012f, bounds.minZ},
                    {x + 0.025f, 0.012f, bounds.maxZ},
                    {x, 0.012f, bounds.maxZ}, floorR * 1.6f, floorG * 1.4f,
                    floorB * 1.25f, 1.0f, floorMaterial);
        }
        for (float z = firstGridZ; z <= bounds.maxZ; z += 2.0f) {
            AddQuad(vertices, {bounds.minX, 0.013f, z},
                    {bounds.maxX, 0.013f, z},
                    {bounds.maxX, 0.013f, z + 0.025f},
                    {bounds.minX, 0.013f, z + 0.025f},
                    floorR * 1.6f, floorG * 1.4f, floorB * 1.25f,
                    1.0f, floorMaterial);
        }
    }

    if (!state.world || state.world->HasGroundPlane()) {
        AddQuad(vertices, {bounds.minX, ceilingY, bounds.minZ},
                {bounds.minX, ceilingY, bounds.maxZ},
                {bounds.maxX, ceilingY, bounds.maxZ},
                {bounds.maxX, ceilingY, bounds.minZ}, 1.0f, 1.0f, 1.0f,
                1.0f, 4.0f);
    }

    if (state.world) {
        for (const auto& wall : state.world->GetWalls()) {
            AddWallBrush(vertices, wall);
        }
        static const char* const ghostSprite[] = {
            "....DDDD....", "...DPPPPD...", "..DPPPPPPD..", ".DPPPPPPPPD.",
            ".DPPPPPPPPD.", "DPPPRPPPRPPD", "DPPPRPPPRPPD", "DPPPPPPPPPPD",
            "DPPPPPPPPPPD", "DPPPPPPPPPPD", ".DPPPPPPPPD.", ".DPPPVVPPPD.",
            "..DPVVVVPD..", "...DVVVD....", "...D...D....", "..DD...DD..."
        };
        static const char* const marineSprite[] = {
            "....WWWW....", "...WCCCCW...", "..WCCCCCCW..", "..WCCCCCCW..",
            ".WCCCCCCCCW.", "WBBBBBBBBBBW", "WBBCCBBCCBBW", "WBBBBBBBBBBW",
            "WBBBBBBBBBBW", ".WBBBBBBBBW.", "..WBBBBBBW..", "...WBBBBW...",
            "...WGCCGW...", "...WGGGGW...", "...W....W...", "..WW....WW.."
        };
        for (const auto& npc : state.world->GetNpcs()) {
            if (npc.aiState == NpcAIState::Dead) continue;
            if (npc.archetype == "Marine") {
                AddPixelBillboard(vertices, npc.position, state.playerYaw, marineSprite,
                                  static_cast<int>(sizeof(marineSprite) / sizeof(marineSprite[0])),
                                  1.0f, 1.8f);
            } else {
                AddPixelBillboard(vertices, npc.position, state.playerYaw, ghostSprite,
                                  static_cast<int>(sizeof(ghostSprite) / sizeof(ghostSprite[0])),
                                  1.5f, 2.1f);
            }
        }
        if (state.showAvatar) {
            AddPixelBillboard(vertices, state.avatarPosition, state.playerYaw,
                              marineSprite,
                              static_cast<int>(sizeof(marineSprite) / sizeof(marineSprite[0])),
                              0.9f, 1.7f);
        }

        for (const auto& entity : state.world->GetEntities()) {
            if (entity.kind == EntityKind::HubPortal) {
                const float portalGlow = 0.55f + pulse * 0.3f;
                const float beaconTop = std::min(6.9f, ceilingY - 0.12f);
                const float beaconBase = std::min(4.2f, beaconTop - 0.65f);
                const float beaconCapBase = std::max(beaconBase, beaconTop - 0.4f);
                static const char* const portalSprite[] = {
                    "....DDDD....", "...DPPPPD...", "..DPVVVVPD..", ".DPVCCCCVPD.",
                    "DPVCCVVCCVPD", "DPVCVOROVCPD", "DPVCVOROVCPD", "DPVCVVVVCVPD",
                    "DPVCVVVVCVPD", "DPVCVOROVCPD", "DPVCVOROVCPD", "DPVCCVVCCVPD",
                    ".DPVCCCCVPD.", "..DPVVVVPD..", "...DPPPPD...", "....DDDD...."
                };
                AddBox(vertices, entity.position.x - 2.2f, 0.0f, entity.position.z - 0.65f,
                       entity.position.x + 2.2f, 0.16f, entity.position.z + 0.65f,
                       0.12f, 0.06f, 0.20f);
                AddBox(vertices, entity.position.x - 0.30f, beaconBase, entity.position.z - 0.30f,
                       entity.position.x + 0.30f, beaconTop - 0.15f, entity.position.z + 0.30f,
                       0.82f, 0.12f, 0.30f);
                AddBox(vertices, entity.position.x - 0.48f, beaconCapBase, entity.position.z - 0.48f,
                       entity.position.x + 0.48f, beaconTop, entity.position.z + 0.48f,
                       1.0f, portalGlow * 0.72f, 0.16f);
                AddQuad(vertices,
                        {entity.position.x - 1.9f, 0.15f, entity.position.z + 0.04f},
                        {entity.position.x + 1.9f, 0.15f, entity.position.z + 0.04f},
                        {entity.position.x + 1.9f, 4.8f, entity.position.z + 0.04f},
                        {entity.position.x - 1.9f, 4.8f, entity.position.z + 0.04f},
                        0.20f, 0.04f, portalGlow, 0.72f);
                AddPixelBillboard(vertices, entity.position, state.playerYaw, portalSprite,
                                  static_cast<int>(sizeof(portalSprite) / sizeof(portalSprite[0])),
                                  3.8f, 4.7f);
            } else if (entity.kind == EntityKind::WeaponPickup ||
                       entity.kind == EntityKind::AmmoPickup) {
                const float size = entity.kind == EntityKind::WeaponPickup ? 0.48f : 0.30f;
                AddBox(vertices, entity.position.x - size, 0.15f, entity.position.z - size,
                       entity.position.x + size, 0.45f, entity.position.z + size,
                       0.88f, entity.kind == EntityKind::WeaponPickup ? 0.68f : 0.82f,
                       0.16f);
            } else if (entity.kind == EntityKind::Checkpoint) {
                AddBox(vertices, entity.position.x - 0.18f, entity.position.y,
                       entity.position.z - 0.18f,
                       entity.position.x + 0.18f, entity.position.y + 2.0f,
                       entity.position.z + 0.18f, 0.12f, 0.82f, 0.62f);
                AddBox(vertices, entity.position.x - 0.38f, entity.position.y + 1.8f,
                       entity.position.z - 0.38f,
                       entity.position.x + 0.38f, entity.position.y + 2.2f,
                       entity.position.z + 0.38f, 0.25f, 1.0f, 0.76f);
            } else if (entity.kind == EntityKind::HealthPickup) {
                const float bob = std::sin(state.elapsedTime * 3.2f +
                                            entity.position.x) * 0.10f;
                const float baseY = 0.30f + bob;
                AddBox(vertices, entity.position.x - 0.34f, baseY,
                       entity.position.z - 0.20f,
                       entity.position.x + 0.34f, baseY + 0.60f,
                       entity.position.z + 0.20f, 0.08f, 0.72f, 0.18f);
                AddBox(vertices, entity.position.x - 0.09f, baseY + 0.08f,
                       entity.position.z - 0.23f,
                       entity.position.x + 0.09f, baseY + 0.52f,
                       entity.position.z + 0.23f, 0.90f, 1.0f, 0.90f);
                AddBox(vertices, entity.position.x - 0.24f, baseY + 0.22f,
                       entity.position.z - 0.23f,
                       entity.position.x + 0.24f, baseY + 0.38f,
                       entity.position.z + 0.23f, 0.90f, 1.0f, 0.90f);
            }
        }
        if (state.moneyDrops) {
            for (const Vec3& drop : *state.moneyDrops) {
                const float bob = std::sin(state.elapsedTime * 4.0f + drop.x) * 0.12f;
                AddBox(vertices, drop.x - 0.22f, 0.35f + bob, drop.z - 0.22f,
                       drop.x + 0.22f, 0.75f + bob, drop.z + 0.22f,
                       0.95f, 0.64f, 0.08f);
            }
        }
    }
}

void GameRenderer::BuildOverlay(const GameRenderState& state) {
    auto& vertices = m_vertices->overlay;
    vertices.clear();
    vertices.reserve(5000);

    if (state.loading) {
        PushRect(vertices, -1.0f, -1.0f, 1.0f, 1.0f,
                 0.018f, 0.022f, 0.032f, 0.96f);
        PushRect(vertices, -0.62f, -0.14f, 0.62f, 0.18f,
                 0.025f, 0.032f, 0.045f, 0.96f);
        PushRect(vertices, -0.58f, 0.105f, -0.30f, 0.13f,
                 0.86f, 0.25f, 0.12f);
        AddText(vertices, "ENTERING THE MAZE", -0.56f, 0.27f, 0.014f,
                0.94f, 0.88f, 0.72f);
        AddText(vertices, "THE BACKEND GATE", -0.48f, -0.31f, 0.009f,
                0.64f, 0.68f, 0.74f);
        const float progress = std::clamp(state.loadingProgress, 0.0f, 1.0f);
        PushRect(vertices, -0.58f, -0.105f, -0.58f + 1.16f * progress, 0.075f,
                 0.82f, 0.20f, 0.10f);
        return;
    }

    if (state.demoComplete) {
        PushRect(vertices, -1.0f, -1.0f, 1.0f, 1.0f, 0.018f, 0.012f, 0.028f);
        PushRect(vertices, -0.275f, -0.49f, 0.275f, 0.49f,
                 0.74f, 0.20f, 0.10f);
        PushRect(vertices, -0.26f, -0.46f, 0.26f, 0.46f,
                 0.035f, 0.025f, 0.045f);
        PushImageQuad(vertices, -0.253125f, -0.45f, 0.253125f, 0.45f);
        AddText(vertices, "THE END OF DEMO,", -0.624f, 0.86f, 0.013f,
                1.0f, 0.78f, 0.40f);
        AddText(vertices, "GAME MADE BY", -0.468f, -0.59f, 0.012f,
                0.86f, 0.82f, 0.90f);
        AddText(vertices, "GARRY CAT", -0.378f, -0.72f, 0.014f,
                1.0f, 0.54f, 0.30f);
        AddText(vertices, "SPACE TO RESTART", -0.432f, -0.92f, 0.009f,
                0.72f, 0.72f, 0.78f);
        return;
    }

    if (!state.showMenu && !state.paused && !state.gameOver && state.obbyMode) {
        PushRect(vertices, -1.0f, 0.78f, 1.0f, 1.0f,
                 0.015f, 0.025f, 0.035f, 0.88f);
        char levelText[24]{};
        char fallsText[24]{};
        std::snprintf(levelText, sizeof(levelText), "OBBY LEVEL %d", state.obbyLevel);
        std::snprintf(fallsText, sizeof(fallsText), "FALLS %d", state.obbyFalls);
        AddText(vertices, levelText, -0.94f, 0.94f, 0.012f,
                0.55f, 1.0f, 0.80f);
        AddText(vertices, fallsText, 0.32f, 0.94f, 0.012f,
                1.0f, 0.78f, 0.34f);
        AddText(vertices, "WASD MOVE  SPACE JUMP", -0.40f, -0.90f, 0.008f,
                0.88f, 0.92f, 0.92f);
        AddText(vertices, "TOUCH GATE  ESC PAUSE  X QUIT", -0.47f, -0.95f, 0.006f,
                0.88f, 0.92f, 0.92f);
    } else if (!state.showMenu && !state.paused && !state.gameOver) {
        PushRect(vertices, -1.0f, -1.0f, 1.0f, -0.75f, 0.025f, 0.02f, 0.035f, 0.88f);
        PushRect(vertices, -0.90f, -0.90f, -0.08f, -0.85f, 0.18f, 0.04f, 0.04f);
        const float healthFraction = std::clamp(state.health / 100.0f, 0.0f, 1.0f);
        PushRect(vertices, -0.89f, -0.89f, -0.89f + 0.80f * healthFraction, -0.86f,
                 0.83f * (1.0f - healthFraction) + 0.15f,
                 0.12f + healthFraction * 0.55f, 0.08f);
        AddText(vertices, "HP", -0.94f, -0.80f, 0.012f, 1.0f, 0.85f, 0.65f);

        char healthText[16]{};
        char scoreText[32]{};
        char moneyText[32]{};
        char levelText[24]{};
        std::snprintf(healthText, sizeof(healthText), "%d", state.health);
        std::snprintf(scoreText, sizeof(scoreText), "SCORE %d", state.score);
        std::snprintf(moneyText, sizeof(moneyText), "GOLD %d", state.money);
        std::snprintf(levelText, sizeof(levelText), "LEVEL %d", state.level);
        AddText(vertices, healthText, -0.40f, -0.80f, 0.012f, 1.0f, 0.85f, 0.65f);
        AddText(vertices, scoreText, 0.16f, -0.80f, 0.012f, 1.0f, 0.82f, 0.35f);
        AddText(vertices, moneyText, 0.60f, -0.80f, 0.009f, 1.0f, 0.82f, 0.35f);
        AddText(vertices, levelText, -0.92f, 0.94f, 0.012f, 0.95f, 0.78f, 0.52f);

        static const char* const swordSwing[] = {
            "S...........", "SS..........", ".SS.........", "..SS........",
            "...SS.......", "....SS......", ".....SS.....", "......SS....",
            ".......SS...", "........GGG.", ".........HH..", ".........HH..",
            ".........HH..", ".........HH..", "........HHH..", "........HHH.."
        };
        static const char* const gunFrame[] = {
            ".............DD", "............DWWD", "...........DBBBB",
            "..........DBBBBB", "....DDDDDDDBBBBB", "...DWWWWWWBBBBB",
            "..DBBBBBBBBBBBB", ".DBBBBBBBBBBBB", "DBBBBBBBBBBDD..",
            "DWWWWWWWWWWD...", "DWWWWWWWWWD.....", ".DWWWWWWDD......",
            "..DDDDDD........", "...DHHHD........", "...DHHHD........",
            "...DDDDD........"
        };
        if (state.swordSwing > 0.0f) {
            AddPixelSprite(vertices, swordSwing, 16, 0.69f, -0.15f, 0.021f, 0.033f);
        } else {
            if (state.gunFlash > 0.0f) {
                PushRect(vertices, 0.54f, -0.25f, 0.62f, -0.21f,
                         1.0f, 0.83f, 0.25f, state.gunFlash);
                PushRect(vertices, 0.56f, -0.32f, 0.64f, -0.28f,
                         1.0f, 0.30f, 0.06f, state.gunFlash);
            }
            AddPixelSprite(vertices, gunFrame, 16, 0.59f, -0.17f, 0.025f, 0.031f);
        }
        PushRect(vertices, -0.009f, -0.035f, 0.009f, 0.035f,
                 0.95f, 0.82f, 0.60f, 0.85f);
        PushRect(vertices, -0.035f, -0.009f, 0.035f, 0.009f,
                 0.95f, 0.82f, 0.60f, 0.85f);
    }

    if (state.showMenu) {
        if (state.obbyMode) {
            PushRect(vertices, -1.0f, -1.0f, 1.0f, 1.0f,
                     0.025f, 0.035f, 0.065f);
            PushRect(vertices, -0.68f, -0.55f, 0.68f, 0.55f,
                     0.015f, 0.025f, 0.045f, 0.92f);
            PushRect(vertices, -0.62f, 0.46f, 0.62f, 0.50f,
                     0.15f, 0.82f, 0.61f);
            AddText(vertices, "OBSIDIAN OBBY", -0.49f, 0.27f, 0.020f,
                    0.62f, 1.0f, 0.82f);
            AddText(vertices, "JUMP THE GHOST GAPS", -0.45f, 0.04f, 0.010f,
                    0.82f, 0.90f, 0.94f);
            AddText(vertices, "SPACE TO BEGIN", -0.38f, -0.20f, 0.014f,
                    1.0f, 0.82f, 0.34f);
            AddText(vertices, "WASD MOVE  MOUSE LOOK", -0.47f, -0.40f, 0.009f,
                    0.82f, 0.90f, 0.94f);
            AddText(vertices, "ESC PAUSE  X QUIT", -0.43f, -0.49f, 0.008f,
                    0.82f, 0.90f, 0.94f);
        } else {
            PushRect(vertices, -1.0f, -1.0f, 1.0f, 1.0f,
                     0.008f, 0.012f, 0.020f, 0.24f);
            PushRect(vertices, -0.98f, -0.91f, -0.03f, 0.91f,
                     0.012f, 0.016f, 0.024f, 0.84f);
            PushRect(vertices, -0.95f, 0.86f, -0.03f, 0.89f,
                     0.82f, 0.20f, 0.10f);
            PushRect(vertices, -0.95f, -0.87f, -0.03f, -0.84f,
                     0.40f, 0.11f, 0.08f);
            AddMenuText(vertices, "THE BACKEND", -0.88f, 0.68f, 0.011f,
                        0.92f, 0.86f, 0.72f);
            AddMenuText(vertices, "GATE DEMO", -0.88f, 0.46f, 0.016f,
                        0.96f, 0.24f, 0.12f);

            if (state.menuSavesOpen) {
                AddMenuText(vertices, "SAVE GAMES", -0.88f, 0.23f, 0.011f,
                            0.78f, 0.80f, 0.84f);
                const char* options[] = {
                    state.saveAvailable ? "LOAD AUTOSAVE" : "NO SAVE DATA",
                    "BACK"
                };
                for (int i = 0; i < 2; ++i) {
                    const float y = 0.06f - i * 0.19f;
                    if (state.menuSelection == i) {
                        PushRect(vertices, -0.91f, y - 0.12f, -0.08f, y + 0.01f,
                                 0.50f, 0.12f, 0.07f, 0.72f);
                    }
                    AddMenuText(vertices, options[i], -0.86f, y, 0.009f,
                                state.menuSelection == i ? 1.0f : 0.72f,
                                state.menuSelection == i ? 0.84f : 0.76f,
                                state.menuSelection == i ? 0.68f : 0.80f);
                }
                PushRect(vertices, 0.10f, -0.56f, 0.94f, 0.46f,
                         0.02f, 0.025f, 0.04f, 0.94f);
                if (state.saveAvailable) {
                    PushTexturedQuad(vertices, 0.13f, -0.43f, 0.91f, 0.37f,
                                     -3.0f);
                    AddMenuText(vertices, "AUTO SAVE - CLICK TO LOAD", 0.18f, -0.50f,
                                0.0065f, 0.94f, 0.86f, 0.70f);
                } else {
                    AddMenuText(vertices, "NO SAVED GAME YET", 0.30f, 0.02f, 0.009f,
                                0.70f, 0.76f, 0.82f);
                }
            } else if (state.menuSettingsOpen) {
                AddMenuText(vertices, "SETTINGS", -0.88f, 0.23f, 0.011f,
                            0.78f, 0.80f, 0.84f);
                char musicText[24]{};
                const char* sensitivity = state.lookSensitivityIndex == 0 ? "LOW"
                    : state.lookSensitivityIndex == 2 ? "HIGH" : "MED";
                char sensitivityText[32]{};
                char fullscreenText[24]{};
                std::snprintf(musicText, sizeof(musicText), "MUSIC: %s",
                              state.musicEnabled ? "ON" : "OFF");
                std::snprintf(sensitivityText, sizeof(sensitivityText),
                              "LOOK SENS: %s", sensitivity);
                std::snprintf(fullscreenText, sizeof(fullscreenText),
                              "FULLSCREEN: %s",
                              state.fullscreenEnabled ? "ON" : "OFF");
                const char* options[] = {
                    musicText, sensitivityText, fullscreenText, "BACK"
                };
                for (int i = 0; i < 4; ++i) {
                    const float y = 0.02f - i * 0.17f;
                    if (state.menuSelection == i) {
                        PushRect(vertices, -0.91f, y - 0.12f, -0.08f, y + 0.01f,
                                 0.50f, 0.12f, 0.07f, 0.72f);
                    }
                    AddMenuText(vertices, options[i], -0.86f, y, 0.009f,
                                state.menuSelection == i ? 1.0f : 0.72f,
                                state.menuSelection == i ? 0.84f : 0.76f,
                                state.menuSelection == i ? 0.68f : 0.80f);
                }
            } else {
                const char* options[] = {
                    "NEW GAME", "SAVE GAMES", "SETTINGS", "QUIT GAME"
                };
                for (int i = 0; i < 4; ++i) {
                    const float y = 0.15f - i * 0.18f;
                    if (state.menuSelection == i) {
                        PushRect(vertices, -0.91f, y - 0.13f, -0.08f, y + 0.01f,
                                 0.50f, 0.12f, 0.07f, 0.72f);
                    }
                    AddMenuText(vertices, options[i], -0.86f, y, 0.010f,
                                state.menuSelection == i ? 1.0f : 0.72f,
                                state.menuSelection == i ? 0.84f : 0.76f,
                                state.menuSelection == i ? 0.68f : 0.80f);
                }
                AddMenuText(vertices, "A GHOST HUNTER STORY", -0.86f, -0.55f, 0.0065f,
                            0.60f, 0.66f, 0.72f);
            }
            PushTexturedQuad(vertices, 0.73f, 0.81f, 0.85f, 0.99f, -4.0f);
            PushTexturedQuad(vertices, 0.86f, 0.81f, 0.99f, 0.99f, -5.0f);
            AddMenuText(vertices, "SOCIAL", 0.74f, 0.75f, 0.0065f,
                        0.84f, 0.84f, 0.86f);
            AddMenuText(vertices, "UP DOWN SELECT", -0.86f, -0.65f, 0.0065f,
                        0.82f, 0.84f, 0.86f);
            AddMenuText(vertices,
                        state.menuSavesOpen ? "ENTER LOAD  ESC BACK"
                                            : "ENTER CONFIRM  ESC BACK",
                        -0.90f, -0.75f, 0.0060f, 0.68f, 0.72f, 0.76f);
        }
    } else if (state.paused) {
        PushRect(vertices, -1.0f, -1.0f, 1.0f, 1.0f,
                 0.01f, 0.012f, 0.025f, 0.65f);
        PushRect(vertices, -0.52f, -0.54f, 0.52f, 0.34f,
                 0.025f, 0.035f, 0.055f, 0.95f);
        PushRect(vertices, -0.46f, 0.26f, 0.46f, 0.29f,
                 0.75f, 0.18f, 0.10f);
        AddText(vertices, "PAUSED", -0.36f, 0.12f, 0.020f,
                1.0f, 0.86f, 0.64f);
        AddText(vertices, "ESC RESUME", -0.30f, -0.08f, 0.010f,
                0.86f, 0.92f, 0.98f);
        PushRect(vertices, -0.43f, -0.29f, 0.43f, -0.12f,
                 0.42f, 0.10f, 0.07f, 0.92f);
        AddText(vertices, "SAVE & MAIN MENU", -0.35f, -0.19f, 0.009f,
                1.0f, 0.84f, 0.68f);
        AddText(vertices, "ENTER OR M / CLICK", -0.35f, -0.37f, 0.007f,
                0.75f, 0.79f, 0.84f);
        AddText(vertices, "X SAVE & QUIT", -0.28f, -0.44f, 0.008f,
                1.0f, 0.40f, 0.28f);
    } else if (state.gameOver) {
        PushRect(vertices, -0.58f, -0.28f, 0.58f, 0.30f, 0.02f, 0.01f, 0.025f, 0.90f);
        if (state.obbyMode) {
            AddText(vertices, "YOU FELL", -0.48f, 0.10f, 0.020f,
                    0.95f, 0.18f, 0.12f);
            AddText(vertices, "SPACE RETRY LEVEL", -0.535f, -0.11f, 0.0105f,
                    1.0f, 0.84f, 0.45f);
        } else {
            AddText(vertices, "YOU DIED", -0.30f, 0.10f, 0.025f, 0.95f, 0.18f, 0.12f);
            AddText(vertices, "SPACE RESTART", -0.40f, -0.11f, 0.014f,
                    1.0f, 0.84f, 0.45f);
        }
    } else if (state.showPortalPrompt) {
        PushRect(vertices, -0.31f, -0.60f, 0.31f, -0.50f, 0.02f, 0.02f, 0.025f, 0.78f);
        AddText(vertices, "WALK INTO PORTAL", -0.26f, -0.54f, 0.009f,
                1.0f, 0.82f, 0.42f);
    }
}

void GameRenderer::DrawVertices(const float* matrix, bool useDepth) {
    auto& data = *m_vertices;
    const std::vector<Vertex>& vertices = useDepth ? data.scene : data.overlay;
    if (vertices.empty() || vertices.size() > kMaxVertices) return;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_context->Map(m_vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    std::memcpy(mapped.pData, vertices.data(), vertices.size() * sizeof(Vertex));
    m_context->Unmap(m_vertexBuffer, 0);

    MatrixBuffer buffer{};
    std::memcpy(buffer.matrix, matrix, sizeof(buffer.matrix));
    buffer.elapsedTime = m_elapsedTime;
    if (FAILED(m_context->Map(m_constantBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    std::memcpy(mapped.pData, &buffer, sizeof(buffer));
    m_context->Unmap(m_constantBuffer, 0);

    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    ID3D11Buffer* buffers[] = {m_vertexBuffer};
    m_context->IASetInputLayout(m_inputLayout);
    m_context->IASetVertexBuffers(0, 1, buffers, &stride, &offset);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->RSSetState(m_rasterizerState);
    m_context->VSSetShader(m_vertexShader, nullptr, 0);
    m_context->VSSetConstantBuffers(0, 1, &m_constantBuffer);
    m_context->PSSetShader(m_pixelShader, nullptr, 0);
    ID3D11ShaderResourceView* textures[] = {
        m_materialTexture, m_endDemoTexture, m_savePreviewTexture,
        m_discordIconTexture, m_youtubeIconTexture
    };
    m_context->PSSetShaderResources(1, 5, textures);
    m_context->PSSetSamplers(1, 1, &m_materialSampler);
    m_context->OMSetDepthStencilState(useDepth ? m_depthEnabled : m_depthDisabled, 0);
    const float blendFactor[4] = {0, 0, 0, 0};
    m_context->OMSetBlendState(m_blendState, blendFactor, 0xffffffff);
    m_context->Draw(static_cast<UINT>(vertices.size()), 0);
}

void GameRenderer::Render(const GameRenderState& state) {
    if (!m_vertices || !m_context || !m_renderTarget || !m_depthView ||
        !m_pixelRenderTarget || !m_pixelShaderResource || !m_materialTexture) return;
    m_elapsedTime = state.elapsedTime;
    m_context->OMSetRenderTargets(1, &m_pixelRenderTarget, m_depthView);
    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(m_renderWidth);
    viewport.Height = static_cast<float>(m_renderHeight);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &viewport);
    const float clearColor[4] = {0.025f, 0.018f, 0.035f, 1.0f};
    m_context->ClearRenderTargetView(m_pixelRenderTarget, clearColor);
    m_context->ClearDepthStencilView(m_depthView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    BuildScene(state);
    float viewProjection[16]{};
    MakeViewProjection(state.playerPosition, state.playerYaw, state.playerPitch,
                       static_cast<float>(m_renderWidth) / static_cast<float>(m_renderHeight),
                       viewProjection);
    DrawVertices(viewProjection, true);

    BuildOverlay(state);
    const float identity[16] = {
        1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1
    };
    DrawVertices(identity, false);

    m_context->OMSetRenderTargets(1, &m_renderTarget, nullptr);
    viewport.Width = static_cast<float>(m_width);
    viewport.Height = static_cast<float>(m_height);
    m_context->RSSetViewports(1, &viewport);
    m_context->OMSetDepthStencilState(m_depthDisabled, 0);
    m_context->IASetInputLayout(nullptr);
    m_context->IASetVertexBuffers(0, 0, nullptr, nullptr, nullptr);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->RSSetState(m_rasterizerState);
    m_context->VSSetShader(m_upscaleVertexShader, nullptr, 0);
    m_context->PSSetShader(m_upscalePixelShader, nullptr, 0);
    m_context->PSSetShaderResources(0, 1, &m_pixelShaderResource);
    m_context->PSSetSamplers(0, 1, &m_pixelSampler);
    m_context->Draw(3, 0);
    ID3D11ShaderResourceView* noResources[] = {nullptr};
    m_context->PSSetShaderResources(0, 1, noResources);
}

} // namespace gc
