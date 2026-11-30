#include "MapGenerator.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <queue>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

constexpr float kRoomSize = 4.0f;
constexpr float kWallHeight = 5.0f;

std::uint64_t EdgeKey(int a, int b) {
    const auto low = static_cast<std::uint32_t>(std::min(a, b));
    const auto high = static_cast<std::uint32_t>(std::max(a, b));
    return (static_cast<std::uint64_t>(low) << 32) | high;
}

void AddMazeWall(gc::HubWorld& world, const std::string& texture,
                 const std::string& name, float x, float z,
                 float width, float depth) {
    world.AddWall(gc::MapWall{
        0, name, {x, 0.0f, z}, {width, kWallHeight, depth}, 0.0f, texture
    });
}

} // namespace

void MapGenerator::Generate(gc::HubWorld& world, int level,
                            std::uint32_t seed) const {
    const int size = 17 + 2 * std::min(std::max(level - 1, 0), 3);
    const int cellCount = size * size;
    const int start = (size / 2) * size + size / 2;
    const float halfExtent = size * kRoomSize * 0.5f;
    const std::string mapName = "RandomMaze_" + std::to_string(level);
    std::mt19937 random(seed);

    world.NewHubMap(mapName);
    const auto defaultEntities = world.GetEntities();
    for (const auto& entity : defaultEntities) {
        world.RemoveEntity(entity.id);
    }
    const auto defaultLights = world.GetLights();
    for (const auto& light : defaultLights) {
        world.RemoveLight(light.id);
    }
    world.SetBounds({-halfExtent, -halfExtent, halfExtent, halfExtent});
    world.SetGroundPlaneEnabled(true);

    std::uniform_int_distribution<int> themeDistribution(0, 2);
    const int theme = themeDistribution(random);
    const char* textures[] = {
        "doom_stone_grid", "hell_flesh_tiles", "uac_metal_plating"
    };
    const std::string floorTexture = textures[theme];
    const std::string wallTexture = "doom_stone_grid";
    world.SetFloorTexture(floorTexture);
    world.SetAmbientClearColor(theme == 1
        ? gc::ColorRGBA{0.16f, 0.055f, 0.07f, 1.0f}
        : theme == 2 ? gc::ColorRGBA{0.07f, 0.11f, 0.16f, 1.0f}
                     : gc::ColorRGBA{0.12f, 0.10f, 0.16f, 1.0f});

    std::unordered_set<std::uint64_t> openEdges;
    std::vector<bool> visited(cellCount, false);
    std::vector<int> stack{start};
    visited[start] = true;
    constexpr std::array<std::array<int, 2>, 4> directions{{
        {{1, 0}}, {{-1, 0}}, {{0, 1}}, {{0, -1}}
    }};

    while (!stack.empty()) {
        const int current = stack.back();
        const int x = current % size;
        const int z = current / size;
        std::array<int, 4> order{{0, 1, 2, 3}};
        std::shuffle(order.begin(), order.end(), random);
        int next = -1;
        for (const int direction : order) {
            const int nx = x + directions[direction][0];
            const int nz = z + directions[direction][1];
            if (nx < 0 || nx >= size || nz < 0 || nz >= size) continue;
            const int candidate = nz * size + nx;
            if (!visited[candidate]) {
                next = candidate;
                break;
            }
        }
        if (next < 0) {
            stack.pop_back();
            continue;
        }
        visited[next] = true;
        openEdges.insert(EdgeKey(current, next));
        stack.push_back(next);
    }

    std::vector<std::uint64_t> closedEdges;
    for (int z = 0; z < size; ++z) {
        for (int x = 0; x < size; ++x) {
            const int current = z * size + x;
            if (x + 1 < size && !openEdges.count(EdgeKey(current, current + 1))) {
                closedEdges.push_back(EdgeKey(current, current + 1));
            }
            if (z + 1 < size && !openEdges.count(EdgeKey(current, current + size))) {
                closedEdges.push_back(EdgeKey(current, current + size));
            }
        }
    }
    std::shuffle(closedEdges.begin(), closedEdges.end(), random);
    const int shortcuts = std::min(static_cast<int>(closedEdges.size()), size);
    for (int i = 0; i < shortcuts; ++i) {
        openEdges.insert(closedEdges[i]);
    }

    std::vector<int> distances(cellCount, -1);
    std::queue<int> pending;
    distances[start] = 0;
    pending.push(start);
    int portalCell = start;
    while (!pending.empty()) {
        const int current = pending.front();
        pending.pop();
        if (distances[current] > distances[portalCell]) portalCell = current;
        const int x = current % size;
        const int z = current / size;
        for (const auto& direction : directions) {
            const int nx = x + direction[0];
            const int nz = z + direction[1];
            if (nx < 0 || nx >= size || nz < 0 || nz >= size) continue;
            const int neighbor = nz * size + nx;
            if (distances[neighbor] >= 0 ||
                !openEdges.count(EdgeKey(current, neighbor))) continue;
            distances[neighbor] = distances[current] + 1;
            pending.push(neighbor);
        }
    }

    const auto cellPosition = [size](int cell) {
        const int x = cell % size;
        const int z = cell / size;
        const float half = size * kRoomSize * 0.5f;
        return gc::Vec3{-half + (x + 0.5f) * kRoomSize, 0.0f,
                        -half + (z + 0.5f) * kRoomSize};
    };

    const gc::Vec3 spawnPosition = cellPosition(start);
    const gc::Vec3 portalPosition = cellPosition(portalCell);
    world.AddEntity(gc::MapEntity{
        0, gc::EntityKind::PlayerSpawn, "MazeStart",
        {spawnPosition.x, 1.65f, spawnPosition.z}, 0.0f, "", ""
    });
    world.AddEntity(gc::MapEntity{
        0, gc::EntityKind::HubPortal, "MazeExit",
        portalPosition, 0.0f, "", "generated_exit"
    });

    for (int z = 0; z < size; ++z) {
        for (int x = 0; x < size; ++x) {
            const int current = z * size + x;
            const gc::Vec3 center = cellPosition(current);
            if (x == 0 || !openEdges.count(EdgeKey(current, current - 1))) {
                AddMazeWall(world, wallTexture, "MazeWall",
                            center.x - kRoomSize * 0.5f, center.z,
                            0.35f, kRoomSize);
            }
            if (z == 0 || !openEdges.count(EdgeKey(current, current - size))) {
                AddMazeWall(world, wallTexture, "MazeWall",
                            center.x, center.z - kRoomSize * 0.5f,
                            kRoomSize, 0.35f);
            }
            if (x == size - 1) {
                AddMazeWall(world, wallTexture, "MazeWall",
                            center.x + kRoomSize * 0.5f, center.z,
                            0.35f, kRoomSize);
            }
            if (z == size - 1) {
                AddMazeWall(world, wallTexture, "MazeWall",
                            center.x, center.z + kRoomSize * 0.5f,
                            kRoomSize, 0.35f);
            }
        }
    }

    std::vector<int> candidates;
    for (int cell = 0; cell < cellCount; ++cell) {
        const int x = cell % size;
        const int z = cell / size;
        const int startDistance = std::abs(x - start % size) +
                                  std::abs(z - start / size);
        const int exitDistance = std::abs(x - portalCell % size) +
                                 std::abs(z - portalCell / size);
        if (startDistance >= 2 && exitDistance >= 3) candidates.push_back(cell);
    }
    std::shuffle(candidates.begin(), candidates.end(), random);

    const int ghostCount = std::clamp(size / 2, 8, 12);
    std::vector<int> ghostCells;
    const auto nearSpawn = std::find_if(candidates.begin(), candidates.end(),
        [size, start](int cell) {
            const int distance = std::abs(cell % size - start % size) +
                                 std::abs(cell / size - start / size);
            return distance <= 3;
        });
    if (nearSpawn != candidates.end()) {
        ghostCells.push_back(*nearSpawn);
    }

    for (const int candidate : candidates) {
        if (static_cast<int>(ghostCells.size()) >= ghostCount) break;
        const bool spacedFromOthers = std::all_of(
            ghostCells.begin(), ghostCells.end(), [size, candidate](int placed) {
                return std::abs(candidate % size - placed % size) +
                       std::abs(candidate / size - placed / size) >= 3;
            });
        if (spacedFromOthers) ghostCells.push_back(candidate);
    }
    for (const int candidate : candidates) {
        if (static_cast<int>(ghostCells.size()) >= ghostCount) break;
        if (std::find(ghostCells.begin(), ghostCells.end(), candidate) == ghostCells.end()) {
            ghostCells.push_back(candidate);
        }
    }

    for (int i = 0; i < static_cast<int>(ghostCells.size()); ++i) {
        const gc::Vec3 position = cellPosition(ghostCells[i]);
        world.AddEntity(gc::MapEntity{
            0, gc::EntityKind::NpcImp, "MazeGhost_" + std::to_string(i + 1),
            position, 0.0f, "", "black_ghost"
        });
    }

    const int healthItemCount = std::min(5, size / 4);
    int healthItemsPlaced = 0;
    for (auto candidate = candidates.rbegin();
         candidate != candidates.rend() && healthItemsPlaced < healthItemCount;
         ++candidate) {
        if (std::find(ghostCells.begin(), ghostCells.end(), *candidate) !=
            ghostCells.end()) continue;
        gc::Vec3 position = cellPosition(*candidate);
        position.y = 0.25f;
        world.AddEntity(gc::MapEntity{
            0, gc::EntityKind::HealthPickup,
            "HealthPickup_" + std::to_string(healthItemsPlaced + 1),
            position, 0.0f, "", ""
        });
        ++healthItemsPlaced;
    }

    world.SpawnNpcsFromEntities();
}
