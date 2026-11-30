#pragma once

#include "gc/World.h"

#include <cstdint>
#include <vector>

struct AutoSaveState {
    gc::Vec3 playerPosition;
    float yaw = 0.0f;
    float pitch = 0.0f;
    int health = 100;
    int score = 0;
    int money = 0;
    int level = 1;
    std::uint32_t worldSeed = 0;
    std::vector<gc::Vec3> moneyDrops;
};

class AutoSave {
public:
    bool Save(const gc::HubWorld& world, const AutoSaveState& state) const;
    bool Load(gc::HubWorld& world, AutoSaveState& state) const;
    bool Exists() const;
};
