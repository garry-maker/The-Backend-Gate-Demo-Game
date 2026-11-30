#pragma once
#include "Export.h"
#include "Types.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace gc {

struct AssetEntry {
    std::string id;
    std::string type; // "weapon_def", "npc_def", "texture", "map"
    std::string path;
    bool loaded = false;
};

class GARRYCAT_API AssetRegistry {
public:
    bool LoadManifest(const std::string& manifestPath);
    void RegisterAsset(const AssetEntry& entry);
    bool MarkLoaded(const std::string& id, bool loaded = true);
    const AssetEntry* Find(const std::string& id) const;
    std::vector<AssetEntry> GetAll() const;

private:
    std::unordered_map<std::string, AssetEntry> m_assets;
};

} // namespace gc