#include "game/monster_state.hpp"
#include "game/guest_ram.hpp"
#include "game/control_context.hpp"
#include <algorithm>

namespace mhp3rd::game::combat {
Monsters read_monsters(const Ram &ram) {
    if (control_context::read(ram).scene != control_context::Scene::Quest) return {};
    constexpr std::uint32_t table = 0x09C0D3C0u;
    if (!ram.contains(table, kMonsterSlots * 4u + 4u)) return {};
    const auto count = ram.load32(table + kMonsterSlots * 4u);
    if (count == 0 || count > kMonsterSlots) return {};
    Monsters result;
    for (unsigned slot = 0; slot < kMonsterSlots; ++slot) {
        const auto at = ram.load32(table + slot * 4u);
        if (at < 0x08800000u || at > 0x0A000000u - 0x420u || (at & 3u) || !ram.contains(at, 0x420u)) continue;
        if (ram.load16(at + 0x1E4u) != slot) continue;
        const auto kind = ram.load8(at + 0x1E8u);
        // P2G allocates small monsters in slots 0 and 1 too. Use the allocator's species flag.
        const auto flags = 0x09BB3C20u + kind * 0x1D0u + 0x5Cu;
        if (!ram.contains(flags, 1u)) continue;
        const auto maximum = static_cast<std::int16_t>(ram.load16(at + 0x41Eu));
        const auto health = static_cast<std::int16_t>(ram.load16(at + 0x2E4u));
        if (maximum <= 0 || health < 0 || health > maximum) continue;
        result.push_back({at, slot, kind, health, maximum, 0, 0, (ram.load8(flags) & 4u) != 0});
        if (result.size() == count) break;
    }
    return result;
}

// shortcut: one net HP change per slot per frame until P2G has a verified hit-source hook.
void track_loss(Monsters &current, const Monsters &previous, std::uint64_t now) {
    for (auto &m : current) {
        const auto old = std::find_if(previous.begin(), previous.end(), [&](const Monster &p) {
            return p.slot == m.slot && p.address == m.address && p.kind == m.kind && p.maximum == m.maximum;
        });
        if (old == previous.end()) continue;
        if (old->health > m.health) {
            m.loss = old->health - m.health;
            m.until = now + 900000u;
        } else if (old->health == m.health && old->until > now && old->until - now <= 900000u) {
            m.loss = old->loss;
            m.until = old->until;
        }
    }
}

Monsters visible_monsters(Monsters monsters, bool large_only, bool damage_only) {
    std::erase_if(monsters, [=](const Monster &m) {
        return (large_only && !m.large) || (!m.loss && (damage_only || !m.health));
    });
    return monsters;
}
} // namespace mhp3rd::game::combat
