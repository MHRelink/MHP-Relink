#include "game/control_context.hpp"
#include "game/guest_ram.hpp"
#include "mhp3rd_profile.hpp"
#include <string_view>

namespace mhp3rd::game::control_context {
namespace {
constexpr auto kTask = kOverlaySlots[0];
Context snapshot;
bool named(const Ram &ram, std::uint32_t at, std::string_view name) {
    if (!ram.contains(at, 64u) || ram.load32(at) != 0x336F574Du || ram.load32(at + 8u) != at) return false;
    for (std::size_t i = 0; i < name.size(); ++i)
        if (ram.load8(at + 32u + static_cast<std::uint32_t>(i)) != name[i]) return false;
    return ram.load8(at + 32u + static_cast<std::uint32_t>(name.size())) == 0u;
}
}
Context read(const Ram &ram) {
    if (named(ram, kTask, "game_task.ovl")) return {Scene::Quest, false};
    if (named(ram, kTask, "lobby_task.ovl")) return {Scene::Hub, false};
    return {};
}
bool refresh(const Ram &ram) {
    const auto next = read(ram);
    const bool changed = next != snapshot;
    snapshot = next;
    return changed;
}
Context current() { return snapshot; }
} // namespace mhp3rd::game::control_context
