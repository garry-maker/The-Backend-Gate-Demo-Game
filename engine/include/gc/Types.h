#pragma once
#include <string>
#include <cstdint>

namespace gc {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct ColorRGBA {
    float r = 0.12f;
    float g = 0.12f;
    float b = 0.16f;
    float a = 1.0f;
};

struct MapBounds {
    // Map files store BOUNDS minX minZ maxX maxZ.
    float minX = -10.0f;
    float minZ = -10.0f;
    float maxX = 10.0f;
    float maxZ = 20.0f;
};

enum class EntityKind : uint8_t {
    PlayerSpawn,
    HubPortal,
    NpcImp,
    NpcMarine,
    WeaponPickup,
    AmmoPickup,
    Checkpoint,
    HealthPickup
};

struct MapEntity {
    uint32_t id = 0;
    EntityKind kind = EntityKind::PlayerSpawn;
    std::string name;
    Vec3 position;
    float yawDegrees = 0.0f;
    std::string targetMap; // Used by HubPortal
    std::string tag;       // Weapon id or NPC behavior tag
};

struct MapWall {
    uint32_t id = 0;
    std::string name;
    // Map files store WALL id name x y z width height depth yaw texture.
    Vec3 position; // Center of the footprint; y is the base height
    Vec3 size{4.0f, 3.0f, 0.5f};
    float yawDegrees = 0.0f;
    std::string texture = "doom_stone_grid";
};

struct PointLight {
    uint32_t id = 0;
    std::string name = "TorchLight";
    Vec3 position{0.0f, 3.0f, 0.0f};
    ColorRGBA color{1.0f, 0.55f, 0.2f, 1.0f};
    float radius = 8.0f;
    float intensity = 1.5f;
};

} // namespace gc