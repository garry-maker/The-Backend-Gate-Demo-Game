#pragma once

#include "Export.h"

#include <string>

namespace gc {

class GARRYCAT_API AudioSystem {
public:
    AudioSystem() = default;
    ~AudioSystem();
    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;

    bool PlayMusic(const std::string& path);
    bool PlayEffect(const std::string& path);
    void StopMusic();
    void Shutdown();

private:
    bool m_musicOpen = false;
};

} // namespace gc
