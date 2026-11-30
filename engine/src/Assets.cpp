#include "gc/Assets.h"
#include <fstream>
#include <sstream>

namespace gc {

bool AssetRegistry::LoadManifest(const std::string& manifestPath) {
    std::ifstream file(manifestPath);
    if (!file.is_open()) {
        return false;
    }

    // Lightweight line-based parser for entries formatted as:
    // asset <id> <type> <path>
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string tag, id, type, path;
        if (iss >> tag >> id >> type >> path && tag == "asset") {
            RegisterAsset(AssetEntry{id, type, path, false});
        }
    }
    return true;
}

void AssetRegistry::RegisterAsset(const AssetEntry& entry) {
    m_assets[entry.id] = entry;
}

bool AssetRegistry::MarkLoaded(const std::string& id, bool loaded) {
    auto it = m_assets.find(id);
    if (it == m_assets.end()) return false;
    it->second.loaded = loaded;
    return true;
}

const AssetEntry* AssetRegistry::Find(const std::string& id) const {
    auto it = m_assets.find(id);
    if (it == m_assets.end()) return nullptr;
    return &it->second;
}

std::vector<AssetEntry> AssetRegistry::GetAll() const {
    std::vector<AssetEntry> out;
    out.reserve(m_assets.size());
    for (const auto& kv : m_assets) {
        out.push_back(kv.second);
    }
    return out;
}

} // namespace gc