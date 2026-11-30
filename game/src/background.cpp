#include "background.h"

#include "GameRenderer.h"
#include "MapGenerator.h"
#include "npc/evil_ghost.h"

#include <cmath>

namespace gc {

bool MainMenuBackground::Initialize(HubWorld& world, const MapGenerator& generator,
                                    EvilGhost& ghostNavigation,
                                    std::uint32_t seed) {
    generator.Generate(world, 1, seed);
    if (!ghostNavigation.ConfigureMazeNavigation(world)) return false;

    for (const auto& entity : world.GetEntities()) {
        if (entity.kind == EntityKind::PlayerSpawn) {
            m_cameraPosition = entity.position;
            m_cameraYaw = 0.12f;
            for (const auto& npc : world.GetNpcs()) {
                if (npc.archetype != "Imp") continue;
                NpcInstance* menuGhost = world.FindNpc(npc.entityId);
                if (!menuGhost) break;
                menuGhost->position = {m_cameraPosition.x + 1.1f, 0.0f,
                                       m_cameraPosition.z + 1.9f};
                menuGhost->spawnPosition = menuGhost->position;
                break;
            }
            return true;
        }
    }
    return false;
}

void MainMenuBackground::Update(HubWorld& world, EvilGhost& ghostNavigation,
                                float dt) const {
    world.UpdateNpcs(dt, m_cameraPosition, false);
    ghostNavigation.UpdateMazeNavigation(world, m_cameraPosition, dt);
}

void MainMenuBackground::ApplyTo(GameRenderState& state, float elapsedTime) const {
    state.playerPosition = m_cameraPosition;
    state.playerYaw = m_cameraYaw + std::sin(elapsedTime * 0.18f) * 0.035f;
    state.playerPitch = 0.035f;
}

} // namespace gc
