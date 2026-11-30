#include "gc/Audio.h"

#include <windows.h>
#include <mmsystem.h>

namespace gc {
namespace {

constexpr const char* kMusicAlias = "GarryCatGameMusic";

bool SendMusicCommand(const std::string& command) {
    char errorText[256]{};
    const MCIERROR result = mciSendStringA(command.c_str(), nullptr, 0, nullptr);
    if (result == 0) return true;
    if (mciGetErrorStringA(result, errorText, static_cast<UINT>(sizeof(errorText)))) {
        OutputDebugStringA("Audio: ");
        OutputDebugStringA(errorText);
        OutputDebugStringA("\n");
    }
    return false;
}

} // namespace

AudioSystem::~AudioSystem() {
    Shutdown();
}

bool AudioSystem::PlayMusic(const std::string& path) {
    StopMusic();
    const std::string openCommand = "open \"" + path + "\" type waveaudio alias " + kMusicAlias;
    if (!SendMusicCommand(openCommand)) return false;
    m_musicOpen = true;
    const std::string playCommand = std::string("play ") + kMusicAlias + " repeat";
    if (!SendMusicCommand(playCommand)) {
        StopMusic();
        return false;
    }
    return true;
}

bool AudioSystem::PlayEffect(const std::string& path) {
    if (PlaySoundA(path.c_str(), nullptr, SND_ASYNC | SND_FILENAME | SND_NODEFAULT)) {
        return true;
    }
    OutputDebugStringA(("Audio effect could not be played: " + path + "\n").c_str());
    return false;
}

void AudioSystem::StopMusic() {
    if (!m_musicOpen) return;
    SendMusicCommand(std::string("stop ") + kMusicAlias);
    SendMusicCommand(std::string("close ") + kMusicAlias);
    m_musicOpen = false;
}

void AudioSystem::Shutdown() {
    PlaySoundA(nullptr, nullptr, 0);
    StopMusic();
}

} // namespace gc
