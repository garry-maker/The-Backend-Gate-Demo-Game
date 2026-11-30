#pragma once

enum class MainMenuAction {
    None,
    StartGame,
    OpenSaves,
    LoadSave,
    ToggleMusic,
    ToggleFullscreen,
    OpenDiscord,
    OpenYouTube,
    Quit
};

class MainMenu {
public:
    MainMenuAction HandleInput(bool upPressed, bool downPressed,
                               bool confirmPressed, bool backPressed,
                               bool mouseClicked, float mouseX, float mouseY,
                               bool saveAvailable);

    bool IsSettingsOpen() const { return m_settingsOpen; }
    bool IsSavesOpen() const { return m_savesOpen; }
    bool IsMusicEnabled() const { return m_musicEnabled; }
    bool IsFullscreenEnabled() const { return m_fullscreenEnabled; }
    void SetFullscreenEnabled(bool enabled) { m_fullscreenEnabled = enabled; }
    int GetSelection() const { return m_selection; }
    int GetLookSensitivityIndex() const { return m_sensitivityIndex; }
    float GetLookSensitivity() const;

private:
    MainMenuAction ConfirmSelection(bool saveAvailable);
    bool m_settingsOpen = false;
    bool m_savesOpen = false;
    bool m_musicEnabled = true;
    bool m_fullscreenEnabled = true;
    int m_selection = 0;
    int m_sensitivityIndex = 1;
};
