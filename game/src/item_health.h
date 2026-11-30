#pragma once

#include "gc/World.h"

namespace gc {

class AudioSystem;

class HealthItem {
public:
    static int CollectNearby(HubWorld& world, const Vec3& player,
                             int& health, AudioSystem& audio);
};

} // namespace gc
