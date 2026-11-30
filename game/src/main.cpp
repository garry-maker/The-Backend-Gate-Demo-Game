#include "gc/Engine.h"
#include "gc/Audio.h"
#include "GameRenderer.h"
#include "MapGenerator.h"
#include "autosave.h"
#include "background.h"
#include "item_health.h"
#include "mainmenu.h"
#include "npc/evil_ghost.h"

#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

bool IsKeyDown(int key) {
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

float DistanceXZ(const gc::Vec3& a, const gc::Vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

void SetMouseCapture(HWND hwnd, bool capture, bool& captured) {
    if (capture == captured) return;
    if (capture) {
        RECT client{};
        GetClientRect(hwnd, &client);
        POINT topLeft{client.left, client.top};
        POINT bottomRight{client.right, client.bottom};
        ClientToScreen(hwnd, &topLeft);
        ClientToScreen(hwnd, &bottomRight);
        RECT clip{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
        ClipCursor(&clip);
        ShowCursor(FALSE);
        POINT center{(client.left + client.right) / 2,
                     (client.top + client.bottom) / 2};
        ClientToScreen(hwnd, &center);
        SetCursorPos(center.x, center.y);
    } else {
        ClipCursor(nullptr);
        ShowCursor(TRUE);
    }
    captured = capture;
}

bool IsBlockedByWall(const gc::HubWorld& world, const gc::Vec3& position) {
    for (const auto& wall : world.GetWalls()) {
        const float dx = position.x - wall.position.x;
        const float dz = position.z - wall.position.z;
        const float yaw = wall.yawDegrees * 0.0174532925f;
        const float localX = dx * std::cos(yaw) + dz * std::sin(yaw);
        const float localZ = -dx * std::sin(yaw) + dz * std::cos(yaw);
        const float playerFeet = position.y - 1.6f;
        const float playerHead = position.y + 0.15f;
        if (playerHead > wall.position.y &&
            playerFeet < wall.position.y + wall.size.y &&
            std::abs(localX) <= wall.size.x * 0.5f + 0.30f &&
            std::abs(localZ) <= wall.size.z * 0.5f + 0.30f) {
            return true;
        }
    }
    return false;
}

void DamageTarget(gc::HubWorld& world, uint32_t targetNpc, float damage,
                  std::vector<gc::Vec3>& moneyDrops, int& score,
                  gc::AudioSystem& audio) {
    if (targetNpc == 0) return;
    gc::NpcInstance* npc = world.FindNpc(targetNpc);
    const bool wasAlive = npc && gc::EvilGhost::IsHostile(*npc);
    const gc::Vec3 dropPosition = npc ? npc->position : gc::Vec3{};
    const bool hit = gc::EvilGhost::Damage(world, targetNpc, damage);
    if (hit) audio.PlayEffect("assets/audio/ghost_hit.wav");
    npc = world.FindNpc(targetNpc);
    if (wasAlive && npc && npc->aiState == gc::NpcAIState::Dead) {
        moneyDrops.push_back(dropPosition);
        score += 100;
        audio.PlayEffect("assets/audio/ghost_death.wav");
    }
}

struct MapStart {
    gc::Vec3 player{0.0f, 1.65f, -6.0f};
    gc::Vec3 gate{0.0f, 0.0f, 18.0f};
    std::string nextMap;
};

MapStart ReadMapStart(const gc::HubWorld& world) {
    MapStart start{};
    for (const auto& entity : world.GetEntities()) {
        switch (entity.kind) {
            case gc::EntityKind::PlayerSpawn:
                start.player = entity.position;
                break;
            case gc::EntityKind::HubPortal:
                start.gate = entity.position;
                start.nextMap = entity.targetMap;
                break;
            default:
                break;
        }
    }
    return start;
}

void StartNewGame(const MapStart& mapStart, gc::Vec3& player, float& yaw,
                  int& health, int& score, int& money, int& level,
                  std::vector<gc::Vec3>& moneyDrops) {
    player = mapStart.player;
    yaw = 0.0f;
    health = 100;
    score = 0;
    money = 0;
    level = 1;
    moneyDrops.clear();
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    gc::EngineConfig config{};
    config.windowTitle = L"The Backend Gate Demo";
    config.width = 1280;
    config.height = 720;
    config.borderlessFullscreen = true;
    config.assetManifestPath = "assets/manifest.json";
    config.initialMapPath = "assets/hub_map.gcmap";

    gc::GarryCatEngine engine;
    if (!engine.Initialize(config)) {
        MessageBoxW(nullptr, L"Failed to initialize GarryCatEngine.", L"Error",
                    MB_OK | MB_ICONERROR);
        return -1;
    }
    gc::AudioSystem audio;
    const std::string menuMusicPath = "assets/audio/menu_theme.wav";
    const std::string gameMusicPath = "assets/audio/cathedral_loop.wav";
    audio.PlayMusic(menuMusicPath);

    gc::GameRenderer renderer;
    if (!renderer.Initialize(engine.GetD3DDevice(), engine.GetD3DContext(),
                             engine.GetRenderTargetView(), engine.GetWidth(), engine.GetHeight())) {
        MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                    L"Failed to initialize the DirectX game renderer.", L"Error",
                    MB_OK | MB_ICONERROR);
        engine.Shutdown();
        return -1;
    }

    MapGenerator mapGenerator;
    gc::EvilGhost mazeGhostNavigation;
    gc::MainMenuBackground menuBackground;
    if (!menuBackground.Initialize(engine.World(), mapGenerator,
                                   mazeGhostNavigation, 0xBACC3D5u)) {
        MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                    L"Failed to create the main menu maze.", L"Map Error",
                    MB_OK | MB_ICONERROR);
        audio.Shutdown();
        renderer.Shutdown();
        engine.Shutdown();
        return -1;
    }
    MapStart mapStart = ReadMapStart(engine.World());
    std::uint32_t worldSeed = 0;
    bool mazeNavigationEnabled = true;
    MainMenu mainMenu;
    AutoSave autoSave;
    bool saveAvailable = autoSave.Exists();
    const HWND gameWindow = static_cast<HWND>(engine.GetWindowHandle());
    gc::Vec3 player = mapStart.player;
    std::vector<gc::Vec3> moneyDrops;
    gc::Vec3 gate = mapStart.gate;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float groundY = mapStart.player.y;
    float jumpVelocity = 0.0f;
    float npcAttackTimer = 0.0f;
    float swordCooldown = 0.0f;
    float swordSwingTimer = 0.0f;
    float gunCooldown = 0.0f;
    float gunFlashTimer = 0.0f;
    float elapsedTime = 0.0f;
    int health = 100;
    int score = 0;
    int money = 0;
    int level = 1;
    bool inMainMenu = true;
    bool loading = false;
    float loadingTimer = 0.0f;
    bool pendingLoadSave = false;
    bool gameSessionActive = false;
    bool paused = false;
    bool gameOver = false;
    bool demoComplete = false;
    bool enterWasDown = false;
    bool escapeWasDown = false;
    bool upWasDown = false;
    bool downWasDown = false;
    bool mWasDown = false;
    bool jumpWasDown = false;
    bool swordWasDown = false;
    bool mouseWasDown = false;
    bool mouseCaptured = false;

    auto restartGame = [&]() {
        std::random_device seedSource;
        worldSeed = seedSource();
        mapGenerator.Generate(engine.World(), 1, worldSeed);
        mazeNavigationEnabled =
            mazeGhostNavigation.ConfigureMazeNavigation(engine.World());
        mapStart = ReadMapStart(engine.World());
        StartNewGame(mapStart, player, yaw, health, score, money,
                     level, moneyDrops);
        groundY = mapStart.player.y;
        jumpVelocity = 0.0f;
        pitch = 0.0f;
        gate = mapStart.gate;
        npcAttackTimer = 0.0f;
        swordCooldown = 0.0f;
        swordSwingTimer = 0.0f;
        gunCooldown = 0.0f;
        gunFlashTimer = 0.0f;
        gameOver = false;
        demoComplete = false;
        paused = false;
        inMainMenu = false;
        gameSessionActive = true;
        if (mainMenu.IsMusicEnabled()) audio.PlayMusic(gameMusicPath);
        return true;
    };

    auto loadAutoSave = [&]() {
        AutoSaveState savedState{};
        if (!autoSave.Load(engine.World(), savedState)) return false;
        mazeNavigationEnabled =
            mazeGhostNavigation.ConfigureMazeNavigation(engine.World());
        if (!mazeNavigationEnabled) return false;
        mapStart = ReadMapStart(engine.World());
        player = savedState.playerPosition;
        yaw = savedState.yaw;
        pitch = savedState.pitch;
        health = savedState.health;
        score = savedState.score;
        money = savedState.money;
        level = savedState.level;
        worldSeed = savedState.worldSeed;
        moneyDrops = std::move(savedState.moneyDrops);
        groundY = mapStart.player.y;
        gate = mapStart.gate;
        jumpVelocity = 0.0f;
        npcAttackTimer = 0.0f;
        swordCooldown = 0.0f;
        swordSwingTimer = 0.0f;
        gunCooldown = 0.0f;
        gunFlashTimer = 0.0f;
        gameOver = health <= 0;
        demoComplete = false;
        paused = false;
        inMainMenu = false;
        gameSessionActive = true;
        if (mainMenu.IsMusicEnabled()) audio.PlayMusic(gameMusicPath);
        return true;
    };

    const auto makeAutoSaveState = [&]() {
        AutoSaveState savedState{};
        savedState.playerPosition = player;
        savedState.yaw = yaw;
        savedState.pitch = pitch;
        savedState.health = health;
        savedState.score = score;
        savedState.money = money;
        savedState.level = level;
        savedState.worldSeed = worldSeed;
        savedState.moneyDrops = moneyDrops;
        return savedState;
    };

    auto returnToMainMenu = [&]() {
        if (!autoSave.Save(engine.World(), makeAutoSaveState())) {
            MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                        L"Could not save your game before returning to the menu.",
                        L"Save Error", MB_OK | MB_ICONERROR);
            return;
        }
        saveAvailable = autoSave.Exists();
        if (!menuBackground.Initialize(engine.World(), mapGenerator,
                                       mazeGhostNavigation, 0xBACC3D5u)) {
            MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                        L"Your game was saved, but the menu maze could not be created.",
                        L"Menu Error", MB_OK | MB_ICONERROR);
            return;
        }
        mapStart = ReadMapStart(engine.World());
        mazeNavigationEnabled = true;
        if (!renderer.ReloadSavePreview()) {
            MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                        L"The autosave preview could not be loaded.", L"Save Warning",
                        MB_OK | MB_ICONWARNING);
        }
        gameSessionActive = false;
        inMainMenu = true;
        paused = false;
        gameOver = false;
        demoComplete = false;
        if (mainMenu.IsMusicEnabled()) audio.PlayMusic(menuMusicPath);
    };

    while (engine.Tick()) {
        const float dt = engine.GetDeltaTime();
        elapsedTime += dt;
        const bool enterDown = IsKeyDown(VK_RETURN);
        const bool escapeDown = IsKeyDown(VK_ESCAPE);
        const bool mDown = IsKeyDown('M');
        const bool upDown = IsKeyDown(VK_UP);
        const bool downDown = IsKeyDown(VK_DOWN);
        const bool jumpDown = IsKeyDown(VK_SPACE);
        const bool swordDown = IsKeyDown('Q');
        const bool fireDown = IsKeyDown(VK_LBUTTON);
        float mouseX = 0.0f;
        float mouseY = 0.0f;
        if (fireDown) {
            POINT cursor{};
            RECT client{};
            if (GetCursorPos(&cursor) && ScreenToClient(gameWindow, &cursor) &&
                GetClientRect(gameWindow, &client) &&
                client.right > client.left && client.bottom > client.top) {
                mouseX = 2.0f * static_cast<float>(cursor.x - client.left) /
                             static_cast<float>(client.right - client.left) - 1.0f;
                mouseY = 1.0f - 2.0f * static_cast<float>(cursor.y - client.top) /
                             static_cast<float>(client.bottom - client.top);
            }
        }
        if (IsKeyDown('X')) break;
        const bool enterPressed = enterDown && !enterWasDown;
        const bool escapePressed = escapeDown && !escapeWasDown;
        const bool mPressed = mDown && !mWasDown;
        const bool upPressed = upDown && !upWasDown;
        const bool downPressed = downDown && !downWasDown;
        const bool jumpPressed = jumpDown && !jumpWasDown;
        const bool swordPressed = swordDown && !swordWasDown;
        const bool mouseClicked = fireDown && !mouseWasDown;
        const bool pauseMenuClicked =
            mouseClicked && mouseX >= -0.43f && mouseX <= 0.43f &&
            mouseY >= -0.29f && mouseY <= -0.12f;

        bool justStarted = false;
        if (loading) {
            loadingTimer += dt;
            if (loadingTimer >= 0.65f) {
                if (pendingLoadSave) {
                    justStarted = loadAutoSave();
                    if (!justStarted) {
                        MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                                    L"The autosave could not be loaded.", L"Save Error",
                                    MB_OK | MB_ICONERROR);
                    }
                    pendingLoadSave = false;
                } else {
                    justStarted = restartGame();
                }
                loading = false;
                loadingTimer = 0.0f;
            }
        } else if (inMainMenu) {
            const MainMenuAction action = mainMenu.HandleInput(
                upPressed, downPressed, enterPressed || jumpPressed, escapePressed,
                mouseClicked, mouseX, mouseY, saveAvailable);
            if (action == MainMenuAction::StartGame) {
                loading = true;
                loadingTimer = 0.0f;
            } else if (action == MainMenuAction::LoadSave) {
                loading = true;
                loadingTimer = 0.0f;
                pendingLoadSave = true;
            } else if (action == MainMenuAction::ToggleMusic) {
                if (mainMenu.IsMusicEnabled()) {
                    audio.PlayMusic(menuMusicPath);
                } else {
                    audio.StopMusic();
                }
            } else if (action == MainMenuAction::ToggleFullscreen) {
                if (engine.SetBorderlessFullscreen(mainMenu.IsFullscreenEnabled())) {
                    renderer.ResizeTarget(engine.GetRenderTargetView(),
                                          engine.GetWidth(), engine.GetHeight());
                } else {
                    mainMenu.SetFullscreenEnabled(engine.IsBorderlessFullscreen());
                    MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                                L"Could not change the display mode.", L"Display Error",
                                MB_OK | MB_ICONERROR);
                }
            } else if (action == MainMenuAction::OpenDiscord) {
                const HINSTANCE result = ShellExecuteW(
                    nullptr, L"open",
                    L"https://discord.com/users/1444341056580616325",
                    nullptr, nullptr, SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(result) <= 32) {
                    MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                                L"Could not open the Discord profile.", L"Link Error",
                                MB_OK | MB_ICONERROR);
                }
            } else if (action == MainMenuAction::OpenYouTube) {
                const HINSTANCE result = ShellExecuteW(
                    nullptr, L"open", L"https://www.youtube.com/@garrycat_1",
                    nullptr, nullptr, SW_SHOWNORMAL);
                if (reinterpret_cast<INT_PTR>(result) <= 32) {
                    MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                                L"Could not open the YouTube channel.", L"Link Error",
                                MB_OK | MB_ICONERROR);
                }
            } else if (action == MainMenuAction::Quit) {
                break;
            }
        } else if (paused) {
            if (escapePressed) {
                paused = false;
            } else if (enterPressed || mPressed || pauseMenuClicked) {
                returnToMainMenu();
            }
        } else if ((gameOver || demoComplete) && (enterPressed || jumpPressed)) {
            loading = true;
            loadingTimer = 0.0f;
        } else if (!inMainMenu && !gameOver && !demoComplete && escapePressed) {
            paused = true;
        }

        const bool wantsMouseCapture = !inMainMenu && !loading && !gameOver &&
                                       !demoComplete && !paused &&
                                       GetForegroundWindow() == gameWindow;
        SetMouseCapture(gameWindow, wantsMouseCapture, mouseCaptured);
        if (mouseCaptured) {
            RECT client{};
            GetClientRect(gameWindow, &client);
            POINT center{(client.left + client.right) / 2,
                         (client.top + client.bottom) / 2};
            POINT cursor{};
            if (GetCursorPos(&cursor) && ScreenToClient(gameWindow, &cursor)) {
                const float sensitivity = mainMenu.GetLookSensitivity();
                yaw += static_cast<float>(cursor.x - center.x) * sensitivity;
                pitch = std::clamp(pitch -
                                       static_cast<float>(cursor.y - center.y) *
                                           sensitivity * 0.875f,
                                   -0.75f, 0.75f);
            }
            ClientToScreen(gameWindow, &center);
            SetCursorPos(center.x, center.y);
        }

        bool showGatePrompt = false;
        if (inMainMenu && !loading) {
            menuBackground.Update(engine.World(), mazeGhostNavigation, dt);
        }
        if (!inMainMenu && !gameOver && !demoComplete && !paused && !justStarted) {
            if (jumpPressed && player.y <= groundY + 0.01f) {
                jumpVelocity = 6.8f;
            }
            if (player.y > groundY || jumpVelocity > 0.0f) {
                jumpVelocity -= 18.0f * dt;
                player.y += jumpVelocity * dt;
                if (player.y <= groundY) {
                    player.y = groundY;
                    jumpVelocity = 0.0f;
                }
            }

            const float turnInput = (IsKeyDown(VK_RIGHT) ? 1.0f : 0.0f)
                                  - (IsKeyDown(VK_LEFT) ? 1.0f : 0.0f);
            yaw += turnInput * 1.9f * dt;

            float forward = (IsKeyDown('W') ? 1.0f : 0.0f)
                          - (IsKeyDown('S') ? 1.0f : 0.0f);
            float strafe = (IsKeyDown('D') ? 1.0f : 0.0f)
                         - (IsKeyDown('A') ? 1.0f : 0.0f);
            const float inputLength = std::sqrt(forward * forward + strafe * strafe);
            if (inputLength > 0.0f) {
                forward /= inputLength;
                strafe /= inputLength;
                const float speed = 4.8f * dt;
                const float moveX = (std::sin(yaw) * forward + std::cos(yaw) * strafe) * speed;
                const float moveZ = (std::cos(yaw) * forward - std::sin(yaw) * strafe) * speed;
                gc::Vec3 candidate = player;
                candidate.x += moveX;
                candidate.z += moveZ;
                if (!IsBlockedByWall(engine.World(), candidate)) {
                    player = candidate;
                } else {
                    candidate = player;
                    candidate.x += moveX;
                    if (!IsBlockedByWall(engine.World(), candidate)) player.x = candidate.x;
                    candidate = player;
                    candidate.z += moveZ;
                    if (!IsBlockedByWall(engine.World(), candidate)) player.z = candidate.z;
                }
            }
            const gc::MapBounds& bounds = engine.World().GetBounds();
            player.x = std::clamp(player.x, bounds.minX + 0.6f, bounds.maxX - 0.6f);
            player.z = std::clamp(player.z, bounds.minZ + 0.6f, bounds.maxZ - 0.6f);
            gc::HealthItem::CollectNearby(engine.World(), player, health, audio);

            swordCooldown = std::max(0.0f, swordCooldown - dt);
            swordSwingTimer = std::max(0.0f, swordSwingTimer - dt);
            gunCooldown = std::max(0.0f, gunCooldown - dt);
            gunFlashTimer = std::max(0.0f, gunFlashTimer - dt);
            npcAttackTimer = std::max(0.0f, npcAttackTimer - dt);

            if (swordPressed && swordCooldown <= 0.0f) {
                swordCooldown = 0.55f;
                swordSwingTimer = 0.35f;
                audio.PlayEffect("assets/audio/sword_swing.wav");
                const uint32_t targetNpc =
                    gc::EvilGhost::FindVisibleTarget(engine.World(), player, yaw, pitch,
                                                     2.7f, 0.35f);
                DamageTarget(engine.World(), targetNpc, 35.0f, moneyDrops, score, audio);
            }
            if (fireDown && gunCooldown <= 0.0f) {
                gunCooldown = 0.28f;
                gunFlashTimer = 0.10f;
                audio.PlayEffect("assets/audio/pistol_fire.wav");
                const uint32_t targetNpc =
                    gc::EvilGhost::FindVisibleTarget(engine.World(), player, yaw, pitch,
                                                     30.0f, 0.25f);
                DamageTarget(engine.World(), targetNpc, 80.0f, moneyDrops, score, audio);
            }

            engine.World().UpdateNpcs(dt, player, !mazeNavigationEnabled);
            if (mazeNavigationEnabled) {
                mazeGhostNavigation.UpdateMazeNavigation(engine.World(), player, dt);
            }
            for (const auto& npc : engine.World().GetNpcs()) {
                if (!gc::EvilGhost::IsHostile(npc)) continue;
                if (DistanceXZ(player, npc.position) <= 1.7f && npcAttackTimer <= 0.0f) {
                    health = std::max(0, health - 12);
                    npcAttackTimer = 1.0f;
                    if (health == 0) gameOver = true;
                    break;
                }
            }

            for (auto drop = moneyDrops.begin(); drop != moneyDrops.end();) {
                if (DistanceXZ(player, *drop) < 1.25f) {
                    drop = moneyDrops.erase(drop);
                    money += 10;
                    score += 50;
                    audio.PlayEffect("assets/audio/gold_pickup.wav");
                } else {
                    ++drop;
                }
            }

            const float distanceToGate = DistanceXZ(player, gate);
            showGatePrompt = distanceToGate < 5.0f;
            if (distanceToGate < 1.8f) {
                audio.PlayEffect("assets/audio/gate_whoosh.wav");
                if (level >= 3) {
                    demoComplete = true;
                } else {
                    const int nextLevel = level + 1;
                    bool loadedNextMap = true;
                    if (mapStart.nextMap.empty()) {
                        mapGenerator.Generate(
                            engine.World(), nextLevel,
                            worldSeed + static_cast<std::uint32_t>(nextLevel) * 0x9E3779B9u);
                    } else {
                        loadedNextMap = engine.World().LoadFromFile(mapStart.nextMap);
                    }
                    if (!loadedNextMap) {
                        MessageBoxW(static_cast<HWND>(engine.GetWindowHandle()),
                                    L"The gate's target map could not be loaded.", L"Map Error",
                                    MB_OK | MB_ICONERROR);
                    } else {
                        mazeNavigationEnabled =
                            mazeGhostNavigation.ConfigureMazeNavigation(engine.World());
                        level = nextLevel;
                        mapStart = ReadMapStart(engine.World());
                        player = mapStart.player;
                        groundY = mapStart.player.y;
                        jumpVelocity = 0.0f;
                        gate = mapStart.gate;
                        yaw = 0.0f;
                        pitch = 0.0f;
                        npcAttackTimer = 0.0f;
                        moneyDrops.clear();
                    }
                }
            }
        }

        gc::GameRenderState renderState{};
        renderState.playerPosition = player;
        renderState.playerYaw = yaw;
        renderState.playerPitch = pitch;
        renderState.world = &engine.World();
        renderState.moneyDrops = &moneyDrops;
        renderState.health = health;
        renderState.score = score;
        renderState.money = money;
        renderState.level = level;
        renderState.elapsedTime = elapsedTime;
        renderState.swordSwing = swordSwingTimer / 0.35f;
        renderState.gunFlash = gunFlashTimer / 0.10f;
        renderState.showMenu = inMainMenu;
        renderState.menuSettingsOpen = mainMenu.IsSettingsOpen();
        renderState.menuSavesOpen = mainMenu.IsSavesOpen();
        renderState.saveAvailable = saveAvailable;
        renderState.musicEnabled = mainMenu.IsMusicEnabled();
        renderState.fullscreenEnabled = mainMenu.IsFullscreenEnabled();
        renderState.menuSelection = mainMenu.GetSelection();
        renderState.lookSensitivityIndex = mainMenu.GetLookSensitivityIndex();
        renderState.loading = loading;
        renderState.loadingProgress = loadingTimer / 0.65f;
        renderState.paused = paused;
        renderState.gameOver = gameOver;
        renderState.demoComplete = demoComplete;
        renderState.showPortalPrompt = showGatePrompt;
        if (inMainMenu) {
            menuBackground.ApplyTo(renderState, elapsedTime);
        }

        engine.BeginFrame({0.035f, 0.025f, 0.055f, 1.0f});
        renderer.Render(renderState);
        engine.EndFrame();

        enterWasDown = enterDown;
        escapeWasDown = escapeDown;
        upWasDown = upDown;
        downWasDown = downDown;
        mWasDown = mDown;
        jumpWasDown = jumpDown;
        swordWasDown = swordDown;
        mouseWasDown = fireDown;
    }

    SetMouseCapture(gameWindow, false, mouseCaptured);
    if (gameSessionActive) {
        if (!autoSave.Save(engine.World(), makeAutoSaveState())) {
            MessageBoxW(gameWindow,
                        L"Autosave failed. Your previous save may still be available.",
                        L"Save Error", MB_OK | MB_ICONERROR);
        }
    }
    audio.Shutdown();
    renderer.Shutdown();
    engine.Shutdown();
    return 0;
}
