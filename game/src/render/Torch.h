#pragma once

#include "gc/Types.h"

#include <vector>

namespace gc {

struct TorchBox {
    Vec3 minimum;
    Vec3 maximum;
    ColorRGBA color;
    float material = -1.0f;
};

void BuildTorch(const PointLight& light, float baseY, float flicker,
                std::vector<TorchBox>& boxes);

} // namespace gc
