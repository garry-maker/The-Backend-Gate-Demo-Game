#pragma once
#include "Export.h"
#include "Types.h"
#include "Assets.h"
#include "Weapon.h"
#include "World.h"
#include <string>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct ID3D11RenderTargetView;

namespace gc {

struct EngineConfig {
    std::wstring windowTitle = L"GarryCatEngine";
    int width = 1280;
    int height = 720;
    bool borderlessFullscreen = false;
    std::string assetManifestPath = "assets/manifest.json";
    std::string initialMapPath = "assets/hub_map.gcmap";
};

class GARRYCAT_API GarryCatEngine {
public:
    GarryCatEngine();
    ~GarryCatEngine();

    GarryCatEngine(const GarryCatEngine&) = delete;
    GarryCatEngine& operator=(const GarryCatEngine&) = delete;

    bool Initialize(const EngineConfig& config);
    void Shutdown();
    bool SetBorderlessFullscreen(bool enabled);

    // Steps one frame; returns false when window closes or quit is requested
    bool Tick();

    void BeginFrame(const ColorRGBA& clearColor);
    void EndFrame();

    void* GetWindowHandle() const { return m_hwnd; }
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }
    bool IsBorderlessFullscreen() const { return m_borderlessFullscreen; }
    float GetDeltaTime() const { return m_dt; }

    AssetRegistry& Assets() { return m_assets; }
    WeaponSystem& Weapons() { return m_weapons; }
    HubWorld& World() { return m_world; }

    Vec3& PlayerPos() { return m_playerPos; }
    const Vec3& PlayerPos() const { return m_playerPos; }
    // i added a expose
    ID3D11Device* GetD3DDevice() const { return m_device; }
    ID3D11DeviceContext* GetD3DContext() const { return m_context; }
    ID3D11RenderTargetView* GetRenderTargetView() const { return m_rtv; }

private:
    bool InitWindow(const std::wstring& title, int width, int height);
    bool InitDirectX11(int width, int height);
    void ShutdownDirectX11();
    void RegisterDefaultDoomAssetsAndWeapons();

    void* m_hwnd = nullptr;
    int m_width = 1280;
    int m_height = 720;
    int m_windowedWidth = 1280;
    int m_windowedHeight = 720;
    float m_dt = 0.016f;
    uint64_t m_lastCounter = 0;
    uint64_t m_perfFreq = 1;
    bool m_running = false;
    bool m_borderlessFullscreen = false;

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    IDXGISwapChain* m_swapChain = nullptr;
    ID3D11RenderTargetView* m_rtv = nullptr;

    AssetRegistry m_assets;
    WeaponSystem m_weapons;
    HubWorld m_world;
    Vec3 m_playerPos{0.0f, 1.7f, -6.0f};
};

} // namespace gc