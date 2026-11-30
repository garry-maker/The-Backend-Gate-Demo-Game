#include "gc/Weapon.h"
#include <algorithm>
#include <cmath>

namespace gc {

void WeaponSystem::RegisterWeapon(const WeaponDef& def) {
    m_weapons.push_back(def);
    if (m_weapons.size() == 1) {
        m_ammoInMag = def.magazineSize;
    }
}

bool WeaponSystem::SelectWeapon(const std::string& id) {
    for (size_t i = 0; i < m_weapons.size(); ++i) {
        if (m_weapons[i].id == id) {
            m_activeIndex = i;
            m_state = WeaponState::Idle;
            m_timer = 0.0f;
            m_ammoInMag = std::min(m_ammoInMag, m_weapons[i].magazineSize);
            if (m_ammoInMag <= 0) {
                m_ammoInMag = m_weapons[i].magazineSize;
            }
            return true;
        }
    }
    return false;
}

const WeaponDef* WeaponSystem::GetActiveWeapon() const {
    if (m_weapons.empty() || m_activeIndex >= m_weapons.size()) return nullptr;
    return &m_weapons[m_activeIndex];
}

bool WeaponSystem::TryFire() {
    const WeaponDef* w = GetActiveWeapon();
    if (!w) return false;
    if (m_state != WeaponState::Idle) return false;
    if (m_ammoInMag <= 0) {
        TriggerReload();
        return false;
    }

    --m_ammoInMag;
    m_state = WeaponState::Firing;
    m_timer = w->fireCooldown;
    m_recoil = 8.0f;
    return true;
}

void WeaponSystem::TriggerReload() {
    const WeaponDef* w = GetActiveWeapon();
    if (!w) return;
    if (m_state == WeaponState::Reloading) return;
    if (m_ammoInMag >= w->magazineSize || m_reserveAmmo <= 0) return;

    m_state = WeaponState::Reloading;
    m_timer = w->reloadTime;
}

void WeaponSystem::Update(float dt, float playerSpeed) {
    if (m_timer > 0.0f) {
        m_timer -= dt;
        if (m_timer <= 0.0f) {
            m_timer = 0.0f;
            if (m_state == WeaponState::Reloading) {
                if (const WeaponDef* w = GetActiveWeapon()) {
                    int needed = w->magazineSize - m_ammoInMag;
                    int transfer = std::min(needed, m_reserveAmmo);
                    m_ammoInMag += transfer;
                    m_reserveAmmo -= transfer;
                }
            }
            m_state = WeaponState::Idle;
        } else if (m_state == WeaponState::Firing && m_timer < (GetActiveWeapon()->fireCooldown * 0.65f)) {
            m_state = WeaponState::Cooldown;
        }
    }

    // Recover recoil smoothly
    m_recoil = std::max(0.0f, m_recoil - dt * 35.0f);

    // Doom-style view bob when moving
    if (playerSpeed > 0.1f) {
        m_bobPhase += dt * (7.0f + playerSpeed * 0.6f);
        m_bobOffset.x = std::cos(m_bobPhase * 0.5f) * 6.0f;
        m_bobOffset.y = std::abs(std::sin(m_bobPhase)) * 5.0f;
    } else {
        m_bobOffset.x *= std::max(0.0f, 1.0f - dt * 10.0f);
        m_bobOffset.y *= std::max(0.0f, 1.0f - dt * 10.0f);
    }
}

} // namespace gc