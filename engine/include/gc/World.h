#pragma once
#include "Export.h"
#include "Types.h"
#include <string>
#include <vector>

namespace gc {

enum class NpcAIState : uint8_t {
    Idle,
    Patrol,
    Alert,
    Attack,
    Dead
};

struct NpcInstance {
    uint32_t entityId = 0;
    std::string name;
    std::string archetype; // "Imp", "Marine"
    Vec3 position;
    float hp = 100.0f;
    float attackCooldown = 0.0f;
    NpcAIState aiState = NpcAIState::Patrol;
    Vec3 spawnPosition;
    float respawnTimer = 0.0f;
};

class GARRYCAT_API HubWorld {
public:
    void NewHubMap(const std::string& mapName);
    bool LoadFromFile(const std::string& filePath);
    bool SaveToFile(const std::string& filePath) const;

    uint32_t AddEntity(const MapEntity& entity);
    bool RemoveEntity(uint32_t entityId);
    MapEntity* FindEntity(uint32_t entityId);
    const std::vector<MapEntity>& GetEntities() const { return m_entities; }

    uint32_t AddWall(const MapWall& wall);
    bool RemoveWall(uint32_t wallId);
    MapWall* FindWall(uint32_t wallId);
    const std::vector<MapWall>& GetWalls() const { return m_walls; }

    uint32_t AddLight(const PointLight& light);
    bool RemoveLight(uint32_t lightId);
    PointLight* FindLight(uint32_t lightId);
    const std::vector<PointLight>& GetLights() const { return m_lights; }

    void SpawnNpcsFromEntities();
    void UpdateNpcs(float dt, const Vec3& playerPos, bool moveHostiles = true);
    NpcInstance* FindNpc(uint32_t entityId);
    bool DamageNpc(uint32_t entityId, float damage);
    void DamageNearestNpc(const Vec3& origin, float maxRange, float damage);

    const std::vector<NpcInstance>& GetNpcs() const { return m_npcs; }
    const std::string& GetMapName() const { return m_mapName; }
    const std::string& GetFloorTexture() const { return m_floorTexture; }
    void SetFloorTexture(const std::string& tex) { m_floorTexture = tex; }
    const MapBounds& GetBounds() const { return m_bounds; }
    void SetBounds(const MapBounds& bounds) { m_bounds = bounds; }
    bool HasGroundPlane() const { return m_groundEnabled; }
    void SetGroundPlaneEnabled(bool enabled) { m_groundEnabled = enabled; }

    ColorRGBA GetAmbientClearColor() const { return m_ambientColor; }
    void SetAmbientClearColor(const ColorRGBA& c) { m_ambientColor = c; }

private:
    std::string m_mapName = "CathedralHub";
    std::string m_floorTexture = "doom_stone_grid";
    MapBounds m_bounds{};
    bool m_groundEnabled = true;
    ColorRGBA m_ambientColor{0.12f, 0.10f, 0.16f, 1.0f};
    std::vector<MapEntity> m_entities;
    std::vector<MapWall> m_walls;
    std::vector<PointLight> m_lights;
    std::vector<NpcInstance> m_npcs;
    uint32_t m_nextId = 1;
};

} // namespace gc