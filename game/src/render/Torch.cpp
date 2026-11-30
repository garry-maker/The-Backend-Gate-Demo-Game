#include "Torch.h"

#include <algorithm>

namespace gc {

void BuildTorch(const PointLight& light, float baseY, float flicker,
                std::vector<TorchBox>& boxes) {
    const float x = light.position.x;
    const float z = light.position.z;
    boxes.push_back({{x - 0.28f, baseY, z - 0.28f},
                     {x + 0.28f, baseY + 0.20f, z + 0.28f},
                     {0.17f, 0.10f, 0.08f, 1.0f}});
    boxes.push_back({{x - 0.11f, baseY + 0.16f, z - 0.11f},
                     {x + 0.11f, baseY + 1.55f, z + 0.11f},
                     {0.30f, 0.14f, 0.08f, 1.0f}});
    boxes.push_back({{x - 0.24f, baseY + 1.35f, z - 0.24f},
                     {x + 0.24f, baseY + 1.58f, z + 0.24f},
                     {0.22f, 0.13f, 0.10f, 1.0f}});
    boxes.push_back({{x - 0.17f, baseY + 1.52f, z - 0.17f},
                     {x + 0.17f, baseY + 2.08f, z + 0.17f},
                     {light.color.r * flicker, light.color.g * flicker,
                      light.color.b * flicker, 1.0f}, 3.0f});
    boxes.push_back({{x - 0.07f, baseY + 1.65f, z - 0.07f},
                     {x + 0.07f, baseY + 2.02f, z + 0.07f},
                     {std::min(1.0f, light.color.r * 0.72f + 0.25f),
                      std::min(1.0f, light.color.g * 0.62f + 0.18f),
                      std::min(1.0f, light.color.b * 0.55f + 0.08f), 1.0f}, 3.0f});
}

} // namespace gc
