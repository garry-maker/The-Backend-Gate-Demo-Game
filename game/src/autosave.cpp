#include "autosave.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

const std::filesystem::path kSaveDirectory(L"assets\\saves");
const std::filesystem::path kMapPath(L"assets\\saves\\autosave.gcmap");
const std::filesystem::path kStatePath(L"assets\\saves\\autosave.dat");
const std::filesystem::path kPreviewPath(L"assets\\saves\\autosave_preview.bmp");

constexpr int kPreviewWidth = 160;
constexpr int kPreviewHeight = 90;

struct Bgr {
    std::uint8_t b;
    std::uint8_t g;
    std::uint8_t r;
};

void SetPixel(std::vector<std::uint8_t>& pixels, int stride, int x, int y,
              Bgr color) {
    if (x < 0 || x >= kPreviewWidth || y < 0 || y >= kPreviewHeight) return;
    const std::size_t offset = static_cast<std::size_t>(y) * stride +
                               static_cast<std::size_t>(x) * 3;
    pixels[offset] = color.b;
    pixels[offset + 1] = color.g;
    pixels[offset + 2] = color.r;
}

void DrawLine(std::vector<std::uint8_t>& pixels, int stride, int x0, int y0,
              int x1, int y1, Bgr color) {
    const int dx = std::abs(x1 - x0);
    const int sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    while (true) {
        SetPixel(pixels, stride, x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        const int doubledError = 2 * error;
        if (doubledError >= dy) {
            error += dy;
            x0 += sx;
        }
        if (doubledError <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

void DrawMarker(std::vector<std::uint8_t>& pixels, int stride, int x, int y,
                int radius, Bgr color) {
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx * dx + dy * dy <= radius * radius) {
                SetPixel(pixels, stride, x + dx, y + dy, color);
            }
        }
    }
}

bool WritePreview(const gc::HubWorld& world, const AutoSaveState& state) {
    const gc::MapBounds& bounds = world.GetBounds();
    const float width = bounds.maxX - bounds.minX;
    const float depth = bounds.maxZ - bounds.minZ;
    if (width <= 0.0f || depth <= 0.0f) return false;

    const int stride = (kPreviewWidth * 3 + 3) & ~3;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(stride) *
                                     kPreviewHeight, 0);
    const auto toPixel = [&](float x, float z) {
        const float u = (x - bounds.minX) / width;
        const float v = (bounds.maxZ - z) / depth;
        return std::pair<int, int>{
            3 + static_cast<int>(std::clamp(u, 0.0f, 1.0f) *
                                 (kPreviewWidth - 7)),
            3 + static_cast<int>(std::clamp(v, 0.0f, 1.0f) *
                                 (kPreviewHeight - 7))
        };
    };

    for (int y = 0; y < kPreviewHeight; ++y) {
        for (int x = 0; x < kPreviewWidth; ++x) {
            SetPixel(pixels, stride, x, y, {23, 18, 30});
        }
    }

    DrawLine(pixels, stride, 2, 2, kPreviewWidth - 3, 2, {90, 75, 96});
    DrawLine(pixels, stride, 2, kPreviewHeight - 3, kPreviewWidth - 3,
             kPreviewHeight - 3, {90, 75, 96});
    DrawLine(pixels, stride, 2, 2, 2, kPreviewHeight - 3, {90, 75, 96});
    DrawLine(pixels, stride, kPreviewWidth - 3, 2, kPreviewWidth - 3,
             kPreviewHeight - 3, {90, 75, 96});

    for (const auto& wall : world.GetWalls()) {
        const float halfWidth = wall.size.x * 0.5f;
        const float halfDepth = wall.size.z * 0.5f;
        const float yaw = wall.yawDegrees * 0.0174532925f;
        const float cosine = std::cos(yaw);
        const float sine = std::sin(yaw);
        const std::array<gc::Vec3, 4> corners{{
            {-halfWidth, 0.0f, -halfDepth},
            {halfWidth, 0.0f, -halfDepth},
            {halfWidth, 0.0f, halfDepth},
            {-halfWidth, 0.0f, halfDepth}
        }};
        std::array<std::pair<int, int>, 4> points{};
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const float x = wall.position.x + corners[i].x * cosine -
                            corners[i].z * sine;
            const float z = wall.position.z + corners[i].x * sine +
                            corners[i].z * cosine;
            points[i] = toPixel(x, z);
        }
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto& from = points[i];
            const auto& to = points[(i + 1) % points.size()];
            DrawLine(pixels, stride, from.first, from.second, to.first,
                     to.second, {142, 128, 145});
        }
    }

    for (const auto& entity : world.GetEntities()) {
        if (entity.kind != gc::EntityKind::HubPortal) continue;
        const auto point = toPixel(entity.position.x, entity.position.z);
        DrawMarker(pixels, stride, point.first, point.second, 3, {35, 185, 255});
    }
    for (const auto& npc : world.GetNpcs()) {
        if (npc.aiState == gc::NpcAIState::Dead) continue;
        const auto point = toPixel(npc.position.x, npc.position.z);
        DrawMarker(pixels, stride, point.first, point.second, 2, {205, 178, 240});
    }
    const auto player = toPixel(state.playerPosition.x, state.playerPosition.z);
    DrawMarker(pixels, stride, player.first, player.second, 3, {45, 70, 255});

    std::ofstream out(kPreviewPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    const std::uint32_t imageSize =
        static_cast<std::uint32_t>(pixels.size());
    const std::uint32_t fileSize = 54 + imageSize;
    const auto writeU16 = [&out](std::uint16_t value) {
        const char bytes[2] = {
            static_cast<char>(value & 0xffu),
            static_cast<char>((value >> 8) & 0xffu)
        };
        out.write(bytes, sizeof(bytes));
    };
    const auto writeU32 = [&out](std::uint32_t value) {
        const char bytes[4] = {
            static_cast<char>(value & 0xffu),
            static_cast<char>((value >> 8) & 0xffu),
            static_cast<char>((value >> 16) & 0xffu),
            static_cast<char>((value >> 24) & 0xffu)
        };
        out.write(bytes, sizeof(bytes));
    };
    out.write("BM", 2);
    writeU32(fileSize);
    writeU32(0);
    writeU32(54);
    writeU32(40);
    writeU32(kPreviewWidth);
    writeU32(static_cast<std::uint32_t>(-kPreviewHeight));
    writeU16(1);
    writeU16(24);
    writeU32(0);
    writeU32(imageSize);
    writeU32(2835);
    writeU32(2835);
    writeU32(0);
    writeU32(0);
    out.write(reinterpret_cast<const char*>(pixels.data()),
              static_cast<std::streamsize>(pixels.size()));
    return out.good();
}

} // namespace

bool AutoSave::Save(const gc::HubWorld& world, const AutoSaveState& state) const {
    std::error_code error;
    std::filesystem::create_directories(kSaveDirectory, error);
    if (error || !world.SaveToFile(kMapPath.string())) return false;

    const std::filesystem::path temporaryPath(kStatePath.wstring() + L".tmp");
    std::ofstream out(temporaryPath, std::ios::trunc);
    if (!out.is_open()) return false;
    out << "GARRYCAT_AUTOSAVE 1\n"
        << state.playerPosition.x << ' ' << state.playerPosition.y << ' '
        << state.playerPosition.z << ' ' << state.yaw << ' ' << state.pitch << '\n'
        << state.health << ' ' << state.score << ' ' << state.money << ' '
        << state.level << ' ' << state.worldSeed << '\n'
        << state.moneyDrops.size() << '\n';
    for (const auto& drop : state.moneyDrops) {
        out << drop.x << ' ' << drop.y << ' ' << drop.z << '\n';
    }
    out.close();
    if (!out.good() ||
        !MoveFileExW(temporaryPath.c_str(), kStatePath.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return false;
    }
    return WritePreview(world, state);
}

bool AutoSave::Load(gc::HubWorld& world, AutoSaveState& state) const {
    std::ifstream in(kStatePath);
    std::string header;
    int version = 0;
    AutoSaveState loaded{};
    std::size_t dropCount = 0;
    if (!(in >> header >> version) || header != "GARRYCAT_AUTOSAVE" ||
        version != 1 ||
        !(in >> loaded.playerPosition.x >> loaded.playerPosition.y >>
          loaded.playerPosition.z >> loaded.yaw >> loaded.pitch >>
          loaded.health >> loaded.score >> loaded.money >> loaded.level >>
          loaded.worldSeed >> dropCount) ||
        dropCount > 10000) {
        return false;
    }
    loaded.moneyDrops.resize(dropCount);
    for (auto& drop : loaded.moneyDrops) {
        if (!(in >> drop.x >> drop.y >> drop.z)) return false;
    }
    if (!std::isfinite(loaded.playerPosition.x) ||
        !std::isfinite(loaded.playerPosition.y) ||
        !std::isfinite(loaded.playerPosition.z) ||
        !std::isfinite(loaded.yaw) || !std::isfinite(loaded.pitch) ||
        loaded.health < 0 || loaded.health > 100 || loaded.level < 1 ||
        loaded.level > 3) {
        return false;
    }
    for (const auto& drop : loaded.moneyDrops) {
        if (!std::isfinite(drop.x) || !std::isfinite(drop.y) ||
            !std::isfinite(drop.z)) return false;
    }
    if (!world.LoadFromFile(kMapPath.string())) return false;
    state = std::move(loaded);
    return true;
}

bool AutoSave::Exists() const {
    std::error_code error;
    const bool mapExists = std::filesystem::is_regular_file(kMapPath, error);
    if (error || !mapExists) return false;
    const bool stateExists = std::filesystem::is_regular_file(kStatePath, error);
    return !error && stateExists;
}
