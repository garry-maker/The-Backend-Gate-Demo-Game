#pragma once

#include "gc/World.h"
#include <vector>

namespace gc {

class EvilGhost {
public:
    static bool IsHostile(const NpcInstance& npc);
    static uint32_t FindVisibleTarget(const HubWorld& world, const Vec3& player,
                                      float yaw, float pitch,
                                      float maxRange, float minFacing);
    static bool Damage(HubWorld& world, uint32_t entityId, float damage);

    bool ConfigureMazeNavigation(const HubWorld& world);
    void UpdateMazeNavigation(HubWorld& world, const Vec3& player, float dt) const;

private:
    int m_mazeColumns = 0;
    int m_mazeRows = 0;
    float m_mazeMinX = 0.0f;
    float m_mazeMinZ = 0.0f;
    std::vector<std::vector<int>> m_mazeNeighbors;
};

} // namespace gc
