#pragma once

#include "gc/World.h"

#include <vector>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;
struct ID3D11ShaderResourceView;
struct ID3D11SamplerState;
struct ID3D11VertexShader;
struct ID3D11PixelShader;
struct ID3D11InputLayout;
struct ID3D11Buffer;
struct ID3D11Texture2D;
struct ID3D11DepthStencilView;
struct ID3D11DepthStencilState;
struct ID3D11BlendState;
struct ID3D11RasterizerState;

namespace gc {

struct VertexBufferData;

struct GameRenderState {
    Vec3 playerPosition;
    Vec3 avatarPosition;
    float playerYaw = 0.0f;
    float playerPitch = 0.0f;
    const HubWorld* world = nullptr;
    const std::vector<Vec3>* moneyDrops = nullptr;
    int health = 100;
    int score = 0;
    int money = 0;
    int level = 1;
    float elapsedTime = 0.0f;
    float swordSwing = 0.0f;
    float gunFlash = 0.0f;
    int obbyLevel = 1;
    int obbyFalls = 0;
    bool showAvatar = false;
    bool obbyMode = false;
    bool showMenu = false;
    bool menuSettingsOpen = false;
    bool menuSavesOpen = false;
    bool saveAvailable = false;
    bool musicEnabled = true;
    bool fullscreenEnabled = true;
    int menuSelection = 0;
    int lookSensitivityIndex = 1;
    bool loading = false;
    float loadingProgress = 0.0f;
    bool paused = false;
    bool gameOver = false;
    bool demoComplete = false;
    bool showPortalPrompt = false;
};

class GameRenderer {
public:
    GameRenderer() = default;
    ~GameRenderer();
    GameRenderer(const GameRenderer&) = delete;
    GameRenderer& operator=(const GameRenderer&) = delete;

    bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context,
                    ID3D11RenderTargetView* renderTarget, int width, int height);
    void Shutdown();
    bool ReloadSavePreview();
    void ResizeTarget(ID3D11RenderTargetView* renderTarget, int width, int height);
    void Render(const GameRenderState& state);

private:
    bool CreatePipeline();
    bool CreatePixelTarget();
    bool CreateDepthBuffer(int width, int height);
    bool CreateEndDemoTexture();
    bool CreateTextureFromFile(const wchar_t* path,
                               ID3D11ShaderResourceView** textureView);
    bool CreateSavePreviewTexture();
    void BuildScene(const GameRenderState& state);
    void BuildOverlay(const GameRenderState& state);
    void DrawVertices(const float* matrix, bool useDepth);

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    ID3D11RenderTargetView* m_renderTarget = nullptr;
    ID3D11Texture2D* m_pixelTexture = nullptr;
    ID3D11RenderTargetView* m_pixelRenderTarget = nullptr;
    ID3D11ShaderResourceView* m_pixelShaderResource = nullptr;
    ID3D11SamplerState* m_pixelSampler = nullptr;
    ID3D11ShaderResourceView* m_materialTexture = nullptr;
    ID3D11ShaderResourceView* m_endDemoTexture = nullptr;
    ID3D11ShaderResourceView* m_savePreviewTexture = nullptr;
    ID3D11ShaderResourceView* m_discordIconTexture = nullptr;
    ID3D11ShaderResourceView* m_youtubeIconTexture = nullptr;
    ID3D11SamplerState* m_materialSampler = nullptr;
    ID3D11VertexShader* m_vertexShader = nullptr;
    ID3D11PixelShader* m_pixelShader = nullptr;
    ID3D11VertexShader* m_upscaleVertexShader = nullptr;
    ID3D11PixelShader* m_upscalePixelShader = nullptr;
    ID3D11InputLayout* m_inputLayout = nullptr;
    ID3D11Buffer* m_vertexBuffer = nullptr;
    ID3D11Buffer* m_constantBuffer = nullptr;
    ID3D11Texture2D* m_depthTexture = nullptr;
    ID3D11DepthStencilView* m_depthView = nullptr;
    ID3D11DepthStencilState* m_depthEnabled = nullptr;
    ID3D11DepthStencilState* m_depthDisabled = nullptr;
    ID3D11BlendState* m_blendState = nullptr;
    ID3D11RasterizerState* m_rasterizerState = nullptr;
    int m_width = 0;
    int m_height = 0;
    int m_renderWidth = 320;
    int m_renderHeight = 180;
    float m_elapsedTime = 0.0f;
    VertexBufferData* m_vertices = nullptr;
};

} // namespace gc
