#pragma once
#include "Export.h"
#include "Types.h"
#include <string>
#include <vector>

namespace gc {

enum class WeaponState : uint8_t {
    Idle,
    Firing,
    Cooldown,
    Reloading
};

struct WeaponDef {
    std::string id;
    std::string displayName;
    int damage = 20;
    int pellets = 1;
    float spreadDegrees = 0.0f;
    float fireCooldown = 0.25f;
    int magazineSize = 12;
    float reloadTime = 1.0f;
    ColorRGBA muzzleFlashColor{1.0f, 0.72f, 0.2f, 1.0f};
};

class GARRYCAT_API WeaponSystem {
public:
    void RegisterWeapon(const WeaponDef& def);
    bool SelectWeapon(const std::string& id);
    const WeaponDef* GetActiveWeapon() const;
    const std::vector<WeaponDef>& GetWeapons() const { return m_weapons; }

    bool TryFire();
    void TriggerReload();
    void Update(float dt, float playerSpeed);

    WeaponState GetState() const { return m_state; }
    int GetAmmoInMag() const { return m_ammoInMag; }
    int GetReserveAmmo() const { return m_reserveAmmo; }
    Vec2 GetViewBobOffset() const { return m_bobOffset; }
    float GetRecoilPitch() const { return m_recoil; }

private:
    std::vector<WeaponDef> m_weapons;
    size_t m_activeIndex = 0;
    WeaponState m_state = WeaponState::Idle;
    float m_timer = 0.0f;
    float m_bobPhase = 0.0f;
    Vec2 m_bobOffset{};
    float m_recoil = 0.0f;
    int m_ammoInMag = 0;
    int m_reserveAmmo = 120;
};

} // namespace gc