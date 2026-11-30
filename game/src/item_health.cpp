#include "item_health.h"

#include "gc/Audio.h"

#include <algorithm>
#include <vector>

namespace gc {

int HealthItem::CollectNearby(HubWorld& world, const Vec3& player,
                              int& health, AudioSystem& audio) {
    constexpr int kMaxHealth = 100;
    constexpr int kHealAmount = 50;
    constexpr float kPickupRangeSquared = 1.44f;
    if (health >= kMaxHealth) return 0;

    std::vector<uint32_t> collected;
    int restoredHealth = health;
    for (const auto& entity : world.GetEntities()) {
        if (entity.kind != EntityKind::HealthPickup ||
            restoredHealth >= kMaxHealth) continue;
        const float dx = player.x - entity.position.x;
        const float dz = player.z - entity.position.z;
        if (dx * dx + dz * dz >= kPickupRangeSquared) continue;
        collected.push_back(entity.id);
        restoredHealth = std::min(kMaxHealth, restoredHealth + kHealAmount);
    }

    for (const uint32_t entityId : collected) {
        world.RemoveEntity(entityId);
    }
    if (!collected.empty()) {
        health = restoredHealth;
        audio.PlayEffect("assets/audio/gold_pickup.wav");
    }
    return static_cast<int>(collected.size());
}

} // namespace gc
