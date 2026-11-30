#include "gc/Engine.h"
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

namespace gc {

namespace {
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
} // namespace

GarryCatEngine::GarryCatEngine() = default;

GarryCatEngine::~GarryCatEngine() {
    Shutdown();
}

bool GarryCatEngine::Initialize(const EngineConfig& config) {
    m_borderlessFullscreen = config.borderlessFullscreen;
    m_windowedWidth = config.width;
    m_windowedHeight = config.height;
    m_width = m_borderlessFullscreen ? GetSystemMetrics(SM_CXSCREEN) : config.width;
    m_height = m_borderlessFullscreen ? GetSystemMetrics(SM_CYSCREEN) : config.height;

    if (!InitWindow(config.windowTitle, m_width, m_height)) {
        return false;
    }
    if (!InitDirectX11(m_width, m_height)) {
        Shutdown();
        return false;
    }

    RegisterDefaultDoomAssetsAndWeapons();
    if (!m_assets.LoadManifest(config.assetManifestPath)) {
        // Fallback already populated by RegisterDefaultDoomAssetsAndWeapons
    }

    if (!m_world.LoadFromFile(config.initialMapPath)) {
        m_world.NewHubMap("CathedralHub");
    }

    for (const auto& e : m_world.GetEntities()) {
        if (e.kind == EntityKind::PlayerSpawn) {
            m_playerPos = e.position;
            break;
        }
    }

    QueryPerformanceFrequency(reinterpret_cast<LARGE_INTEGER*>(&m_perfFreq));
    QueryPerformanceCounter(reinterpret_cast<LARGE_INTEGER*>(&m_lastCounter));
    m_running = true;
    return true;
}

void GarryCatEngine::Shutdown() {
    m_running = false;
    ShutdownDirectX11();
    if (m_hwnd) {
        DestroyWindow(static_cast<HWND>(m_hwnd));
        m_hwnd = nullptr;
    }
}

bool GarryCatEngine::SetBorderlessFullscreen(bool enabled) {
    if (enabled == m_borderlessFullscreen) return true;
    const HWND hwnd = static_cast<HWND>(m_hwnd);
    if (!hwnd || !m_swapChain || !m_context || !m_device) return false;

    const int oldWidth = m_width;
    const int oldHeight = m_height;
    const int newWidth = enabled ? GetSystemMetrics(SM_CXSCREEN) : m_windowedWidth;
    const int newHeight = enabled ? GetSystemMetrics(SM_CYSCREEN) : m_windowedHeight;
    const LONG_PTR oldStyle = GetWindowLongPtrW(hwnd, GWL_STYLE);
    RECT oldRect{};
    if (!GetWindowRect(hwnd, &oldRect)) return false;

    const auto setWindowMode = [&](bool fullscreen) {
        const DWORD style = fullscreen
            ? WS_POPUP
            : WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        SetLastError(0);
        const LONG_PTR previousStyle =
            SetWindowLongPtrW(hwnd, GWL_STYLE, static_cast<LONG_PTR>(style));
        if (previousStyle == 0 && GetLastError() != 0) return false;

        RECT rect{0, 0,
                  fullscreen ? GetSystemMetrics(SM_CXSCREEN) : m_windowedWidth,
                  fullscreen ? GetSystemMetrics(SM_CYSCREEN) : m_windowedHeight};
        if (!fullscreen) AdjustWindowRect(&rect, style, FALSE);
        const int width = rect.right - rect.left;
        const int height = rect.bottom - rect.top;
        const int x = fullscreen ? 0 : (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
        const int y = fullscreen ? 0 : (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
        return SetWindowPos(hwnd, HWND_TOP, x, y, width, height,
                            SWP_FRAMECHANGED | SWP_SHOWWINDOW) != FALSE;
    };

    const auto restoreWindow = [&]() {
        SetWindowLongPtrW(hwnd, GWL_STYLE, oldStyle);
        SetWindowPos(hwnd, nullptr, oldRect.left, oldRect.top,
                     oldRect.right - oldRect.left, oldRect.bottom - oldRect.top,
                     SWP_FRAMECHANGED | SWP_NOZORDER | SWP_SHOWWINDOW);
    };
    const auto createRenderTarget = [&]() {
        ID3D11Texture2D* backBuffer = nullptr;
        const HRESULT getBufferResult = m_swapChain->GetBuffer(
            0, __uuidof(ID3D11Texture2D),
            reinterpret_cast<void**>(&backBuffer));
        if (FAILED(getBufferResult) || !backBuffer) return false;
        const HRESULT targetResult =
            m_device->CreateRenderTargetView(backBuffer, nullptr, &m_rtv);
        backBuffer->Release();
        return SUCCEEDED(targetResult) && m_rtv;
    };

    if (!setWindowMode(enabled)) {
        restoreWindow();
        return false;
    }

    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    if (m_rtv) {
        m_rtv->Release();
        m_rtv = nullptr;
    }
    HRESULT resizeResult = m_swapChain->ResizeBuffers(
        0, static_cast<UINT>(newWidth), static_cast<UINT>(newHeight),
        DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(resizeResult) || !createRenderTarget()) {
        if (m_rtv) {
            m_rtv->Release();
            m_rtv = nullptr;
        }
        if (SUCCEEDED(resizeResult)) {
            m_swapChain->ResizeBuffers(0, static_cast<UINT>(oldWidth),
                                       static_cast<UINT>(oldHeight),
                                       DXGI_FORMAT_UNKNOWN, 0);
        }
        restoreWindow();
        if (!createRenderTarget()) return false;
        m_context->OMSetRenderTargets(1, &m_rtv, nullptr);
        D3D11_VIEWPORT oldViewport{};
        oldViewport.Width = static_cast<float>(oldWidth);
        oldViewport.Height = static_cast<float>(oldHeight);
        oldViewport.MinDepth = 0.0f;
        oldViewport.MaxDepth = 1.0f;
        m_context->RSSetViewports(1, &oldViewport);
        return false;
    }

    m_width = newWidth;
    m_height = newHeight;
    m_borderlessFullscreen = enabled;
    m_context->OMSetRenderTargets(1, &m_rtv, nullptr);
    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(m_width);
    viewport.Height = static_cast<float>(m_height);
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &viewport);
    return true;
}

bool GarryCatEngine::InitWindow(const std::wstring& title, int width, int height) {
    HINSTANCE hInstance = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(reinterpret_cast<ULONG_PTR>(IDC_ARROW)));
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"GarryCatEngineWndClass";

    RegisterClassExW(&wc);

    const DWORD style = m_borderlessFullscreen
        ? WS_POPUP
        : WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect{0, 0, width, height};
    if (!m_borderlessFullscreen) AdjustWindowRect(&rect, style, FALSE);

    HWND hwnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        title.c_str(),
        style,
        m_borderlessFullscreen ? 0 : CW_USEDEFAULT,
        m_borderlessFullscreen ? 0 : CW_USEDEFAULT,
        rect.right - rect.left,
        rect.bottom - rect.top,
        nullptr,
        nullptr,
        hInstance,
        nullptr
    );

    if (!hwnd) return false;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    m_hwnd = hwnd;
    return true;
}

bool GarryCatEngine::InitDirectX11(int width, int height) {
    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = static_cast<UINT>(width);
    scd.BufferDesc.Height = static_cast<UINT>(height);
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = static_cast<HWND>(m_hwnd);
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    UINT createFlags = 0;
#if defined(_DEBUG)
    createFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        createFlags,
        &featureLevel,
        1,
        D3D11_SDK_VERSION,
        &scd,
        &m_swapChain,
        &m_device,
        nullptr,
        &m_context
    );

    if (FAILED(hr)) {
        // Fallback to WARP software rasterizer if hardware D3D11 is unavailable
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            0,
            &featureLevel,
            1,
            D3D11_SDK_VERSION,
            &scd,
            &m_swapChain,
            &m_device,
            nullptr,
            &m_context
        );
        if (FAILED(hr)) return false;
    }

    ID3D11Texture2D* backBuffer = nullptr;
    hr = m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer));
    if (FAILED(hr) || !backBuffer) return false;

    hr = m_device->CreateRenderTargetView(backBuffer, nullptr, &m_rtv);
    backBuffer->Release();
    if (FAILED(hr) || !m_rtv) return false;

    m_context->OMSetRenderTargets(1, &m_rtv, nullptr);

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(width);
    vp.Height = static_cast<float>(height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &vp);
    return true;
}

void GarryCatEngine::ShutdownDirectX11() {
    if (m_rtv) { m_rtv->Release(); m_rtv = nullptr; }
    if (m_swapChain) { m_swapChain->Release(); m_swapChain = nullptr; }
    if (m_context) { m_context->Release(); m_context = nullptr; }
    if (m_device) { m_device->Release(); m_device = nullptr; }
}

void GarryCatEngine::RegisterDefaultDoomAssetsAndWeapons() {
    m_assets.RegisterAsset({"wpn_pistol", "weapon_def", "assets/weapons/pistol.def", true});
    m_assets.RegisterAsset({"wpn_ssg", "weapon_def", "assets/weapons/ssg.def", true});
    m_assets.RegisterAsset({"npc_imp", "npc_def", "assets/npcs/imp.def", true});
    m_assets.RegisterAsset({"npc_marine", "npc_def", "assets/npcs/marine.def", true});
    m_assets.RegisterAsset({"hub_cathedral", "map", "assets/hub_map.gcmap", true});

    m_weapons.RegisterWeapon(WeaponDef{
        "pistol", "HeavyUAC Pistol", 25, 1, 0.8f, 0.18f, 15, 0.85f, {1.0f, 0.78f, 0.3f, 1.0f}
    });
    m_weapons.RegisterWeapon(WeaponDef{
        "ssg", "Twin-Barrel Boomstick", 18, 12, 7.5f, 0.75f, 2, 1.35f, {1.0f, 0.45f, 0.1f, 1.0f}
    });
    m_weapons.SelectWeapon("ssg");
}

bool GarryCatEngine::Tick() {
    if (!m_running) return false;

    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            m_running = false;
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    uint64_t now = 0;
    QueryPerformanceCounter(reinterpret_cast<LARGE_INTEGER*>(&now));
    m_dt = static_cast<float>(static_cast<double>(now - m_lastCounter) / static_cast<double>(m_perfFreq));
    m_lastCounter = now;
    if (m_dt > 0.05f) m_dt = 0.05f;
    if (m_dt <= 0.0f) m_dt = 0.001f;

    return true;
}

void GarryCatEngine::BeginFrame(const ColorRGBA& clearColor) {
    if (!m_context || !m_rtv) return;
    m_context->OMSetRenderTargets(1, &m_rtv, nullptr);
    const float rgba[4] = {clearColor.r, clearColor.g, clearColor.b, clearColor.a};
    m_context->ClearRenderTargetView(m_rtv, rgba);
}

void GarryCatEngine::EndFrame() {
    if (m_swapChain) {
        m_swapChain->Present(1, 0);
    }
}

} // namespace gc