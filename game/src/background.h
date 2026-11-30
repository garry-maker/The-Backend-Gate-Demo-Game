#pragma once

#include "gc/World.h"

#include <cstdint>

class MapGenerator;

namespace gc {

class EvilGhost;
struct GameRenderState;

class MainMenuBackground {
public:
    bool Initialize(HubWorld& world, const MapGenerator& generator,
                    EvilGhost& ghostNavigation, std::uint32_t seed);
    void Update(HubWorld& world, EvilGhost& ghostNavigation, float dt) const;
    void ApplyTo(GameRenderState& state, float elapsedTime) const;

private:
    Vec3 m_cameraPosition{};
    float m_cameraYaw = 0.0f;
};

} // namespace gc
