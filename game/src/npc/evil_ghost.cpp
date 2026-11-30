#include "evil_ghost.h"

#include <algorithm>
#include <cmath>
#include <queue>

namespace gc {
namespace {

constexpr float kMazeCellSize = 4.0f;
constexpr float kGhostAttackDistance = 1.35f;

bool IsRayBlockedByWall(const HubWorld& world, const Vec3& point) {
    for (const auto& wall : world.GetWalls()) {
        const float dx = point.x - wall.position.x;
        const float dz = point.z - wall.position.z;
        const float yaw = wall.yawDegrees * 0.0174532925f;
        const float localX = dx * std::cos(yaw) + dz * std::sin(yaw);
        const float localZ = -dx * std::sin(yaw) + dz * std::cos(yaw);
        if (point.y >= wall.position.y &&
            point.y <= wall.position.y + wall.size.y &&
            std::abs(localX) <= wall.size.x * 0.5f &&
            std::abs(localZ) <= wall.size.z * 0.5f) {
            return true;
        }
    }
    return false;
}

} // namespace

bool EvilGhost::IsHostile(const NpcInstance& npc) {
    return npc.archetype == "Imp" && npc.aiState != NpcAIState::Dead;
}

uint32_t EvilGhost::FindVisibleTarget(const HubWorld& world, const Vec3& player,
                                      float yaw, float pitch,
                                      float maxRange, float minFacing) {
    uint32_t target = 0;
    float nearest = maxRange;
    for (const auto& npc : world.GetNpcs()) {
        if (!IsHostile(npc)) continue;
        const float dx = npc.position.x - player.x;
        const float dy = npc.position.y + 1.05f - player.y;
        const float dz = npc.position.z - player.z;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance <= 0.001f || distance > nearest) continue;

        const float facing = (dx * std::sin(yaw) * std::cos(pitch) +
                              dy * std::sin(pitch) +
                              dz * std::cos(yaw) * std::cos(pitch)) / distance;
        if (facing < minFacing) continue;

        bool blocked = false;
        for (float sample = 0.35f; sample < distance - 0.25f; sample += 0.35f) {
            const float fraction = sample / distance;
            const Vec3 point{player.x + dx * fraction,
                             player.y + dy * fraction,
                             player.z + dz * fraction};
            if (IsRayBlockedByWall(world, point)) {
                blocked = true;
                break;
            }
        }
        if (!blocked) {
            target = npc.entityId;
            nearest = distance;
        }
    }
    return target;
}

bool EvilGhost::Damage(HubWorld& world, uint32_t entityId, float damage) {
    NpcInstance* npc = world.FindNpc(entityId);
    return npc && IsHostile(*npc) && world.DamageNpc(entityId, damage);
}

bool EvilGhost::ConfigureMazeNavigation(const HubWorld& world) {
    m_mazeColumns = 0;
    m_mazeRows = 0;
    m_mazeNeighbors.clear();
    if (world.GetMapName().rfind("RandomMaze_", 0) != 0) return false;

    const MapBounds& bounds = world.GetBounds();
    const float width = bounds.maxX - bounds.minX;
    const float depth = bounds.maxZ - bounds.minZ;
    const int columns = static_cast<int>(std::lround(width / kMazeCellSize));
    const int rows = static_cast<int>(std::lround(depth / kMazeCellSize));
    if (columns < 2 || rows < 2 ||
        std::abs(width - columns * kMazeCellSize) > 0.01f ||
        std::abs(depth - rows * kMazeCellSize) > 0.01f) return false;

    m_mazeColumns = columns;
    m_mazeRows = rows;
    m_mazeMinX = bounds.minX;
    m_mazeMinZ = bounds.minZ;
    m_mazeNeighbors.resize(columns * rows);

    for (int z = 0; z < rows; ++z) {
        for (int x = 0; x < columns; ++x) {
            const int cell = z * columns + x;
            const float centerX = bounds.minX + (x + 0.5f) * kMazeCellSize;
            const float centerZ = bounds.minZ + (z + 0.5f) * kMazeCellSize;
            const auto connect = [&](int neighbor, float nextX, float nextZ) {
                const Vec3 doorway{(centerX + nextX) * 0.5f, 1.0f,
                                   (centerZ + nextZ) * 0.5f};
                if (IsRayBlockedByWall(world, doorway)) return;
                m_mazeNeighbors[cell].push_back(neighbor);
                m_mazeNeighbors[neighbor].push_back(cell);
            };
            if (x + 1 < columns) {
                connect(cell + 1, centerX + kMazeCellSize, centerZ);
            }
            if (z + 1 < rows) {
                connect(cell + columns, centerX, centerZ + kMazeCellSize);
            }
        }
    }

    std::vector<bool> visited(m_mazeNeighbors.size(), false);
    std::queue<int> pending;
    pending.push(0);
    visited[0] = true;
    int reached = 0;
    while (!pending.empty()) {
        const int cell = pending.front();
        pending.pop();
        ++reached;
        for (const int neighbor : m_mazeNeighbors[cell]) {
            if (visited[neighbor]) continue;
            visited[neighbor] = true;
            pending.push(neighbor);
        }
    }
    if (reached != static_cast<int>(m_mazeNeighbors.size())) {
        m_mazeColumns = 0;
        m_mazeRows = 0;
        m_mazeNeighbors.clear();
        return false;
    }
    return true;
}

void EvilGhost::UpdateMazeNavigation(HubWorld& world, const Vec3& player,
                                     float dt) const {
    if (m_mazeColumns <= 0 || m_mazeRows <= 0 || dt <= 0.0f) return;

    const auto cellForPosition = [&](const Vec3& position) {
        const int x = std::clamp(
            static_cast<int>(std::floor((position.x - m_mazeMinX) / kMazeCellSize)),
            0, m_mazeColumns - 1);
        const int z = std::clamp(
            static_cast<int>(std::floor((position.z - m_mazeMinZ) / kMazeCellSize)),
            0, m_mazeRows - 1);
        return z * m_mazeColumns + x;
    };
    const auto centerOfCell = [&](int cell) {
        const int x = cell % m_mazeColumns;
        const int z = cell / m_mazeColumns;
        return Vec3{m_mazeMinX + (x + 0.5f) * kMazeCellSize, 0.0f,
                    m_mazeMinZ + (z + 0.5f) * kMazeCellSize};
    };

    const int playerCell = cellForPosition(player);
    std::vector<int> nextTowardPlayer(m_mazeNeighbors.size(), -1);
    std::queue<int> pending;
    pending.push(playerCell);
    nextTowardPlayer[playerCell] = playerCell;
    while (!pending.empty()) {
        const int cell = pending.front();
        pending.pop();
        for (const int neighbor : m_mazeNeighbors[cell]) {
            if (nextTowardPlayer[neighbor] >= 0) continue;
            nextTowardPlayer[neighbor] = cell;
            pending.push(neighbor);
        }
    }

    for (const auto& current : world.GetNpcs()) {
        if (!IsHostile(current) || current.aiState == NpcAIState::Patrol) continue;
        NpcInstance* npc = world.FindNpc(current.entityId);
        if (!npc) continue;

        const int cell = cellForPosition(npc->position);
        if (nextTowardPlayer[cell] < 0) continue;
        Vec3 destination = player;
        if (cell != playerCell) {
            const Vec3 cellCenter = centerOfCell(cell);
            const float toCenterX = cellCenter.x - npc->position.x;
            const float toCenterZ = cellCenter.z - npc->position.z;
            if (toCenterX * toCenterX + toCenterZ * toCenterZ > 0.25f) {
                destination = cellCenter;
            } else {
                destination = centerOfCell(nextTowardPlayer[cell]);
            }
        }

        const float dx = destination.x - npc->position.x;
        const float dz = destination.z - npc->position.z;
        const float distance = std::sqrt(dx * dx + dz * dz);
        const float playerDistanceX = player.x - npc->position.x;
        const float playerDistanceZ = player.z - npc->position.z;
        if (cell == playerCell &&
            playerDistanceX * playerDistanceX + playerDistanceZ * playerDistanceZ <=
                kGhostAttackDistance * kGhostAttackDistance) {
            continue;
        }
        if (distance <= 0.001f) continue;
        const float step = std::min(2.5f * std::min(dt, 0.1f), distance);
        npc->position.x += dx / distance * step;
        npc->position.z += dz / distance * step;
    }
}

} // namespace gc
