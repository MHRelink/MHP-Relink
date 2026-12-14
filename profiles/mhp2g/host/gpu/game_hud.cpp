#include "gpu/game_hud.hpp"
#include "gpu/ge_state.hpp"
#include "settings/settings.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace mhp3rd::gpu::hud {
namespace {
using Clock = std::chrono::steady_clock;
struct State {
    bool hidden{};
    bool free_camera{};
    bool shown_in_flight{};
    std::string note;
    Clock::time_point note_until{};
    std::uint32_t atlas{};
    Part phase{Part::None};
};

State &state() {
    static State value = [] {
        State initial;
        const char *hide = std::getenv("MHP3RD_HIDE_HUD");
        initial.hidden = hide && *hide == '1';
        return initial;
    }();
    return value;
}

bool free_camera_hides() {
    return settings::current().free_camera_hide_hud;
}

bool hidden_now(const State &s) {
    return s.hidden || (s.free_camera && free_camera_hides() && !s.shown_in_flight);
}

void note_change(State &s, bool before) {
    const bool after = hidden_now(s);
    if (after == before) return;
    s.note = after ? "HUD hidden" : "HUD shown";
    s.note_until = Clock::now() + std::chrono::milliseconds(1500);
    std::cout << "[hud] " << (after ? "hidden" : "shown") << std::endl;
}

} // namespace

void set_hidden(bool hidden) {
    State &s = state();
    const bool before = hidden_now(s);
    s.hidden = hidden;
    if (!hidden && s.free_camera && free_camera_hides()) s.shown_in_flight = true;
    note_change(s, before);
}

// Turns what is on screen around: while the free camera hides the HUD,
// the key shows it for the rest of the flight.
void toggle() {
    set_hidden(!hidden_now(state()));
}

bool hidden() {
    return hidden_now(state());
}

void set_free_camera(bool active) {
    State &s = state();
    // No note: the free camera's own line says it flies.
    s.free_camera = active;
    if (!active) s.shown_in_flight = false;
}

bool active() {
    return hidden();
}

bool available() {
    return true; // main validates the game's executable before launch.
}

double note_seconds_left() {
    const State &s = state();
    return std::chrono::duration<double>(s.note_until - Clock::now()).count();
}

std::string note_text() {
    return state().note;
}

void begin_frame() {
    state().atlas = 0;
    state().phase = Part::None;
}

Part part(const DrawCall &call) {
    auto &s = state();
    const auto &v = call.vertices;
    if (v.empty()) return Part::None;
    const auto &tex = call.texture;
    const bool tile = call.primitive == PrimitiveType::Sprites && v.size() == 2 && tex.enabled &&
        tex.width == 256 && tex.height == 256 && tex.format == TextureFormat::Clut8;
    if (tile && v[0].position[0] == 8 && v[0].position[1] == 8 && v[1].position[0] == 60 && v[1].position[1] == 56 &&
        v[0].texcoord[0] == 0 && v[0].texcoord[1] == 32 && v[1].texcoord[0] == 52 && v[1].texcoord[1] == 80) {
        s.atlas = tex.address;
        return s.phase = Part::Status;
    }
    if (!s.atlas) return Part::None;
    // The quest atlas moves in memory. Anchor on its clock and item frame, not absolute addresses.
    const auto inside = [&](float left, float top, float right, float bottom) {
        for (const auto &vertex : v) {
            const auto &p = vertex.position;
            if (p[0] < left || p[0] > right || p[1] < top || p[1] > bottom) return false;
        }
        return true;
    };
    if (tile && tex.address == s.atlas && v[0].position[0] == 328 && v[0].position[1] == 208 &&
        v[0].texcoord[0] == 0 && v[0].texcoord[1] == 208)
        s.phase = Part::Items;
    if (s.phase == Part::Status && (inside(0, 0, 350, 56) || inside(0, 48, 128, 152))) return Part::Status;
    if ((s.phase == Part::Status || s.phase == Part::Map) && tex.enabled && inside(312, 24, 480, 196))
        return s.phase = Part::Map;
    if (s.phase == Part::Items && inside(304, 168, 480, 272)) return Part::Items;
    // An unrelated draw (dialog, menu, fade) ends this contiguous group.
    s.phase = Part::None;
    return Part::None;
}

bool quest_visible() {
    return state().atlas != 0;
}

bool layout_enabled() {
    const char *value = std::getenv("MHP3RD_HUD_LAYOUT");
    return value == nullptr || std::string_view(value) != "0";
}

} // namespace mhp3rd::gpu::hud
