#include "gc/World.h"
#include <cmath>
#include <fstream>
#include <sstream>

namespace gc {

namespace {
const char* KindToString(EntityKind k) {
    switch (k) {
        case EntityKind::PlayerSpawn:  return "PlayerSpawn";
        case EntityKind::HubPortal:    return "HubPortal";
        case EntityKind::NpcImp:       return "NpcImp";
        case EntityKind::NpcMarine:    return "NpcMarine";
        case EntityKind::WeaponPickup: return "WeaponPickup";
        case EntityKind::AmmoPickup:   return "AmmoPickup";
        case EntityKind::Checkpoint:   return "Checkpoint";
        case EntityKind::HealthPickup: return "HealthPickup";
    }
    return "PlayerSpawn";
}

EntityKind StringToKind(const std::string& s) {
    if (s == "HubPortal")    return EntityKind::HubPortal;
    if (s == "NpcImp")       return EntityKind::NpcImp;
    if (s == "NpcMarine")    return EntityKind::NpcMarine;
    if (s == "WeaponPickup") return EntityKind::WeaponPickup;
    if (s == "AmmoPickup")   return EntityKind::AmmoPickup;
    if (s == "Checkpoint")   return EntityKind::Checkpoint;
    if (s == "HealthPickup") return EntityKind::HealthPickup;
    return EntityKind::PlayerSpawn;
}

float Dist3D(const Vec3& a, const Vec3& b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}
} // namespace

void HubWorld::NewHubMap(const std::string& mapName) {
    m_mapName = mapName;
    m_floorTexture = "doom_stone_grid";
    m_bounds = MapBounds{};
    m_groundEnabled = true;
    m_entities.clear();
    m_walls.clear();
    m_lights.clear();
    m_npcs.clear();
    m_nextId = 1;

    AddEntity(MapEntity{0, EntityKind::PlayerSpawn, "HubStart", {0.0f, 1.7f, -6.0f}, 0.0f, "", ""});
    AddEntity(MapEntity{0, EntityKind::HubPortal, "Gate_SlaughterYard", {-5.0f, 0.0f, 8.0f}, 0.0f, "maps/slaughter_yard.gcmap", ""});
    AddEntity(MapEntity{0, EntityKind::HubPortal, "Gate_ArmoryVault", {5.0f, 0.0f, 8.0f}, 0.0f, "maps/armory_vault.gcmap", ""});
    AddEntity(MapEntity{0, EntityKind::WeaponPickup, "SuperShotgunPedestal", {0.0f, 0.5f, 0.0f}, 0.0f, "", "ssg"});
    AddEntity(MapEntity{0, EntityKind::NpcImp, "GargoyleImp_01", {3.0f, 0.0f, 4.0f}, 180.0f, "", "aggressive"});
    AddEntity(MapEntity{0, EntityKind::NpcMarine, "BunkerGuard_01", {-2.5f, 0.0f, 2.0f}, 90.0f, "", "friendly_hub"});

    AddLight(PointLight{0, "HellfireBrazier", {-4.0f, 2.0f, 5.0f}, {1.0f, 0.35f, 0.1f, 1.0f}, 10.0f, 1.8f});
    AddLight(PointLight{0, "UACBeacon", {4.0f, 2.0f, 5.0f}, {0.2f, 0.75f, 1.0f, 1.0f}, 9.0f, 1.4f});
}

bool HubWorld::LoadFromFile(const std::string& filePath) {
    std::ifstream in(filePath);
    if (!in.is_open()) return false;

    m_entities.clear();
    m_walls.clear();
    m_lights.clear();
    m_bounds = MapBounds{};
    m_groundEnabled = true;
    m_nextId = 1;

    std::string line;
    while (std::getline(in, line)) {
        if (line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string key;
        iss >> key;
        if (key == "MAP") {
            iss >> m_mapName;
        } else if (key == "TEXTURE") {
            iss >> m_floorTexture;
        } else if (key == "BOUNDS") {
            MapBounds bounds{};
            if (iss >> bounds.minX >> bounds.minZ >> bounds.maxX >> bounds.maxZ &&
                bounds.minX < bounds.maxX && bounds.minZ < bounds.maxZ) {
                m_bounds = bounds;
            }
        } else if (key == "GROUND") {
            int enabled = 1;
            if (iss >> enabled) m_groundEnabled = enabled != 0;
        } else if (key == "WALL") {
            MapWall wall{};
            if (iss >> wall.id >> wall.name
                    >> wall.position.x >> wall.position.y >> wall.position.z
                    >> wall.size.x >> wall.size.y >> wall.size.z
                    >> wall.yawDegrees >> wall.texture) {
                m_walls.push_back(wall);
                if (wall.id >= m_nextId) m_nextId = wall.id + 1;
            }
        } else if (key == "AMBIENT") {
            iss >> m_ambientColor.r >> m_ambientColor.g >> m_ambientColor.b >> m_ambientColor.a;
        } else if (key == "LIGHT") {
            PointLight l{};
            if (iss >> l.id >> l.name >> l.position.x >> l.position.y >> l.position.z
                    >> l.color.r >> l.color.g >> l.color.b >> l.radius >> l.intensity) {
                l.color.a = 1.0f;
                m_lights.push_back(l);
                if (l.id >= m_nextId) m_nextId = l.id + 1;
            }
        } else if (key == "ENTITY") {
            MapEntity e{};
            std::string kindStr, name, targetMap, tag;
            if (iss >> e.id >> kindStr >> name >> e.position.x >> e.position.y >> e.position.z >> e.yawDegrees >> targetMap >> tag) {
                e.kind = StringToKind(kindStr);
                e.name = name;
                e.targetMap = (targetMap == "-") ? "" : targetMap;
                e.tag = (tag == "-") ? "" : tag;
                m_entities.push_back(e);
                if (e.id >= m_nextId) m_nextId = e.id + 1;
            }
        }
    }

    SpawnNpcsFromEntities();
    return true;
}

bool HubWorld::SaveToFile(const std::string& filePath) const {
    std::ofstream out(filePath);
    if (!out.is_open()) return false;

    out << "# GarryCatEngine Map File\n";
    out << "MAP " << m_mapName << "\n";
    out << "TEXTURE " << m_floorTexture << "\n";
    out << "BOUNDS " << m_bounds.minX << " " << m_bounds.minZ << " "
        << m_bounds.maxX << " " << m_bounds.maxZ << "\n";
    out << "GROUND " << (m_groundEnabled ? 1 : 0) << "\n";
    out << "AMBIENT " << m_ambientColor.r << " " << m_ambientColor.g << " "
        << m_ambientColor.b << " " << m_ambientColor.a << "\n";

    for (const auto& wall : m_walls) {
        out << "WALL " << wall.id << " " << wall.name << " "
            << wall.position.x << " " << wall.position.y << " " << wall.position.z << " "
            << wall.size.x << " " << wall.size.y << " " << wall.size.z << " "
            << wall.yawDegrees << " " << wall.texture << "\n";
    }

    for (const auto& l : m_lights) {
        out << "LIGHT " << l.id << " " << l.name << " "
            << l.position.x << " " << l.position.y << " " << l.position.z << " "
            << l.color.r << " " << l.color.g << " " << l.color.b << " "
            << l.radius << " " << l.intensity << "\n";
    }

    for (const auto& e : m_entities) {
        out << "ENTITY " << e.id << " "
            << KindToString(e.kind) << " "
            << e.name << " "
            << e.position.x << " " << e.position.y << " " << e.position.z << " "
            << e.yawDegrees << " "
            << (e.targetMap.empty() ? "-" : e.targetMap) << " "
            << (e.tag.empty() ? "-" : e.tag) << "\n";
    }
    return true;
}

uint32_t HubWorld::AddEntity(const MapEntity& entity) {
    MapEntity copy = entity;
    copy.id = m_nextId++;
    m_entities.push_back(copy);
    return copy.id;
}

bool HubWorld::RemoveEntity(uint32_t entityId) {
    for (auto it = m_entities.begin(); it != m_entities.end(); ++it) {
        if (it->id == entityId) {
            m_entities.erase(it);
            return true;
        }
    }
    return false;
}

uint32_t HubWorld::AddWall(const MapWall& wall) {
    MapWall copy = wall;
    copy.id = m_nextId++;
    m_walls.push_back(copy);
    return copy.id;
}

bool HubWorld::RemoveWall(uint32_t wallId) {
    for (auto it = m_walls.begin(); it != m_walls.end(); ++it) {
        if (it->id == wallId) {
            m_walls.erase(it);
            return true;
        }
    }
    return false;
}

MapWall* HubWorld::FindWall(uint32_t wallId) {
    for (auto& wall : m_walls) {
        if (wall.id == wallId) return &wall;
    }
    return nullptr;
}

MapEntity* HubWorld::FindEntity(uint32_t entityId) {
    for (auto& e : m_entities) {
        if (e.id == entityId) return &e;
    }
    return nullptr;
}

uint32_t HubWorld::AddLight(const PointLight& light) {
    PointLight copy = light;
    copy.id = m_nextId++;
    m_lights.push_back(copy);
    return copy.id;
}

bool HubWorld::RemoveLight(uint32_t lightId) {
    for (auto it = m_lights.begin(); it != m_lights.end(); ++it) {
        if (it->id == lightId) {
            m_lights.erase(it);
            return true;
        }
    }
    return false;
}

PointLight* HubWorld::FindLight(uint32_t lightId) {
    for (auto& l : m_lights) {
        if (l.id == lightId) return &l;
    }
    return nullptr;
}

void HubWorld::SpawnNpcsFromEntities() {
    m_npcs.clear();
    for (const auto& e : m_entities) {
        if (e.kind == EntityKind::NpcImp) {
            m_npcs.push_back(NpcInstance{e.id, e.name, "Imp", e.position, 80.0f,
                                         0.0f, NpcAIState::Patrol, e.position, 0.0f});
        } else if (e.kind == EntityKind::NpcMarine) {
            m_npcs.push_back(NpcInstance{e.id, e.name, "Marine", e.position, 120.0f,
                                         0.0f, NpcAIState::Idle, e.position, 0.0f});
        }
    }
}

void HubWorld::UpdateNpcs(float dt, const Vec3& playerPos, bool moveHostiles) {
    for (auto& npc : m_npcs) {
        if (npc.aiState == NpcAIState::Dead) {
            if (npc.archetype == "Imp") {
                npc.respawnTimer -= dt;
                if (npc.respawnTimer <= 0.0f) {
                    npc.hp = 80.0f;
                    npc.position = npc.spawnPosition;
                    npc.attackCooldown = 0.0f;
                    npc.aiState = NpcAIState::Patrol;
                }
            }
            continue;
        }
        if (npc.attackCooldown > 0.0f) npc.attackCooldown -= dt;

        float dist = Dist3D(npc.position, playerPos);
        if (npc.archetype == "Imp") {
            if (dist < 14.0f) {
                npc.aiState = (dist < 5.0f) ? NpcAIState::Attack : NpcAIState::Alert;
                if (moveHostiles && dist > 2.2f) {
                    float dirX = (playerPos.x - npc.position.x) / dist;
                    float dirZ = (playerPos.z - npc.position.z) / dist;
                    npc.position.x += dirX * dt * 2.5f;
                    npc.position.z += dirZ * dt * 2.5f;
                }
            } else {
                npc.aiState = NpcAIState::Patrol;
            }
        }
    }
}

NpcInstance* HubWorld::FindNpc(uint32_t entityId) {
    for (auto& npc : m_npcs) {
        if (npc.entityId == entityId) return &npc;
    }
    return nullptr;
}

bool HubWorld::DamageNpc(uint32_t entityId, float damage) {
    NpcInstance* npc = FindNpc(entityId);
    if (!npc || npc->aiState == NpcAIState::Dead || damage <= 0.0f) return false;
    npc->hp -= damage;
    if (npc->hp <= 0.0f) {
        npc->hp = 0.0f;
        npc->aiState = NpcAIState::Dead;
        npc->respawnTimer = npc->archetype == "Imp" ? 6.0f : 0.0f;
    }
    return true;
}

void HubWorld::DamageNearestNpc(const Vec3& origin, float maxRange, float damage) {
    NpcInstance* closest = nullptr;
    float bestDist = maxRange;
    for (auto& npc : m_npcs) {
        if (npc.aiState == NpcAIState::Dead) continue;
        float d = Dist3D(origin, npc.position);
        if (d <= bestDist) {
            bestDist = d;
            closest = &npc;
        }
    }
    if (closest) {
        DamageNpc(closest->entityId, damage);
    }
}

} // namespace gc