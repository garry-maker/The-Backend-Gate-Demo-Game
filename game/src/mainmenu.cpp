#include "mainmenu.h"

#include <algorithm>

MainMenuAction MainMenu::HandleInput(bool upPressed, bool downPressed,
                                     bool confirmPressed, bool backPressed,
                                     bool mouseClicked, float mouseX, float mouseY,
                                     bool saveAvailable) {
    if ((m_settingsOpen || m_savesOpen) && backPressed) {
        const int returnSelection = m_settingsOpen ? 2 : 1;
        m_settingsOpen = false;
        m_savesOpen = false;
        m_selection = returnSelection;
        return MainMenuAction::None;
    }

    if (mouseClicked) {
        if (mouseX >= 0.73f && mouseX <= 0.85f &&
            mouseY >= 0.81f && mouseY <= 0.99f) {
            return MainMenuAction::OpenDiscord;
        }
        if (mouseX >= 0.86f && mouseX <= 0.99f &&
            mouseY >= 0.81f && mouseY <= 0.99f) {
            return MainMenuAction::OpenYouTube;
        }

        const int itemCount = m_settingsOpen ? 4 : m_savesOpen ? 2 : 4;
        const float firstY = m_settingsOpen ? 0.02f : m_savesOpen ? 0.06f : 0.15f;
        const float stepY = m_settingsOpen ? 0.17f : m_savesOpen ? 0.19f : 0.18f;
        if (mouseX >= -0.95f && mouseX <= -0.05f) {
            for (int i = 0; i < itemCount; ++i) {
                const float y = firstY - i * stepY;
                if (mouseY >= y - 0.13f && mouseY <= y + 0.01f) {
                    m_selection = i;
                    return ConfirmSelection(saveAvailable);
                }
            }
        }
        if (m_savesOpen && saveAvailable && mouseX >= 0.10f &&
            mouseX <= 0.95f && mouseY >= -0.50f && mouseY <= 0.45f) {
            m_selection = 0;
            return MainMenuAction::LoadSave;
        }
    }

    const int itemCount = m_settingsOpen ? 4 : m_savesOpen ? 2 : 4;
    if (upPressed) m_selection = (m_selection + itemCount - 1) % itemCount;
    if (downPressed) m_selection = (m_selection + 1) % itemCount;
    if (!confirmPressed) return MainMenuAction::None;
    return ConfirmSelection(saveAvailable);
}

MainMenuAction MainMenu::ConfirmSelection(bool saveAvailable) {
    if (m_savesOpen) {
        if (m_selection == 0) {
            return saveAvailable ? MainMenuAction::LoadSave : MainMenuAction::None;
        }
        m_savesOpen = false;
        m_selection = 1;
        return MainMenuAction::None;
    }

    if (!m_settingsOpen) {
        if (m_selection == 0) return MainMenuAction::StartGame;
        if (m_selection == 1) {
            m_savesOpen = true;
            m_selection = 0;
        } else if (m_selection == 2) {
            m_settingsOpen = true;
            m_selection = 0;
        } else {
            return MainMenuAction::Quit;
        }
        return MainMenuAction::None;
    }

    if (m_selection == 0) {
        m_musicEnabled = !m_musicEnabled;
        return MainMenuAction::ToggleMusic;
    }
    if (m_selection == 1) {
        m_sensitivityIndex = (m_sensitivityIndex + 1) % 3;
    } else if (m_selection == 2) {
        m_fullscreenEnabled = !m_fullscreenEnabled;
        return MainMenuAction::ToggleFullscreen;
    } else {
        m_settingsOpen = false;
        m_selection = 2;
    }
    return MainMenuAction::None;
}

float MainMenu::GetLookSensitivity() const {
    static constexpr float sensitivities[] = {0.003f, 0.004f, 0.006f};
    return sensitivities[std::clamp(m_sensitivityIndex, 0, 2)];
}
