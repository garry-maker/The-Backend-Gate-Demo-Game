#pragma once

#include "gc/World.h"
#include <cstdint>

class MapGenerator {
public:
    void Generate(gc::HubWorld& world, int level, std::uint32_t seed) const;
};
