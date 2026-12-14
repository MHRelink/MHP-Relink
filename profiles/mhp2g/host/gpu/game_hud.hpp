#pragma once

#include "gpu/hud_layout.hpp"

#include <cstdint>
#include <string>

namespace mhp3rd::gpu {
struct DrawCall;
}

namespace mhp3rd::gpu::hud {

// ULJM05500 draws the quest blocks after the clock. Classify before
// hiding or transforming any of them, including on paused-frame replays.
void begin_frame();
[[nodiscard]] Part part(const DrawCall &call);

// The player's switch (the Hide HUD bind and the menu).
void set_hidden(bool hidden);
void toggle();
[[nodiscard]] bool hidden();
// While the free camera flies (or holds a photo), with
// experimental.free_camera_hide_hud on, the HUD is hidden too.
void set_free_camera(bool active);
// Whether the renderer leaves the HUD out now.
[[nodiscard]] bool active();
[[nodiscard]] bool available();

// A short note after the switch changes: its text, and how long it has left.
[[nodiscard]] double note_seconds_left();
[[nodiscard]] std::string note_text();

[[nodiscard]] bool layout_enabled();
// A quest block was drawn in the last game frame (also valid while paused).
[[nodiscard]] bool quest_visible();

} // namespace mhp3rd::gpu::hud
