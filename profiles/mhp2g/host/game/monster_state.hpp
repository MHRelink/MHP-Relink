#pragma once
#include <cstdint>
#include <vector>
namespace mhp3rd::game {
class Ram;
}
namespace mhp3rd::game::combat {
inline constexpr unsigned kMonsterSlots = 20u;
struct Monster {
    std::uint32_t address{};
    unsigned slot{}, kind{};
    int health{}, maximum{}, loss{};
    std::uint64_t until{};
    bool large{};
};
using Monsters = std::vector<Monster>;
[[nodiscard]] Monsters read_monsters(const Ram &ram);
void track_loss(Monsters &current, const Monsters &previous, std::uint64_t now);
[[nodiscard]] Monsters visible_monsters(Monsters monsters, bool large_only, bool damage_only = false);
} // namespace mhp3rd::game::combat
