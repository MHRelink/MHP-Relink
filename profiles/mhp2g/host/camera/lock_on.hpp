#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace psprecomp {
class GuestMemory;
}

// ULJM05500 follow camera. Its yaw uses 65536 units per turn. Keep the
// game's own pitch presets, collision checks and movement relative to yaw.
namespace mhp3rd::camera {

struct Vec3 {
    float x{};
    float y{};
    float z{};
};

// What lock-on reads in the game. Exposed for tests, which build a stand-in.
namespace lock_on_layout {
inline constexpr std::uint32_t kFlags = 0x04u;
inline constexpr std::uint32_t kOtherArea = 0x4u;
inline constexpr std::uint32_t kPosition = 0x40u;
inline constexpr std::uint32_t kExtent = 0x420u;
} // namespace lock_on_layout

struct LockMonster {
    std::uint32_t address{};
    std::uint32_t slot{};
    Vec3 position;
};

// Live, local targets. Prefer large monsters when present.
[[nodiscard]] std::vector<LockMonster> lock_on_monsters(psprecomp::GuestMemory &memory, const Vec3 &look_at);

// The camera's yaw, in its units, that looks from `from` towards `to`.
[[nodiscard]] std::uint16_t yaw_towards(const Vec3 &from, const Vec3 &to);
// `to` minus `from`, the short way round: -32768..32767.
[[nodiscard]] int yaw_difference(std::uint16_t from, std::uint16_t to);

// What a tap does, given the monsters there are now, the camera (its look-at
// point and yaw), the target locked now, if any, and the ones this lock has
// already gone through. Returns the monster to lock onto, or nothing to let
// go. With nothing locked: the nearest monster within kInView of where the
// camera looks, else the nearest one. Locked: the next monster in the table
// this lock has not been on yet; after the last, nothing.
inline constexpr float kInView = 60.0f; // degrees either side of where the camera looks
[[nodiscard]] std::optional<std::uint32_t> lock_on_pick(const std::vector<LockMonster> &monsters, const Vec3 &look_at,
    std::uint16_t camera_yaw, std::optional<std::uint32_t> current, const std::vector<std::uint32_t> &visited);

// One step of the camera's yaw towards `wanted`: a share of what is left,
// neither too small to finish nor so large that the turn jumps. `weight`
// (0..1) scales the step, down to none; `sign` (+1, -1, 0 for none) is the
// way the previous step went, kept while the rest is near half a turn, where
// the short way round flips from one update to the next.
[[nodiscard]] std::uint16_t lock_on_ease_yaw(
    std::uint16_t current, std::uint16_t wanted, float weight = 1.0f, int sign = 0);

// --- The running lock -------------------------------------------------------

// A tap of the bind, from the flip.
void lock_on_tap();

// What the follow camera's driver hands over on each update, and what it
// gets back: the yaw to put the camera at, and the pitch (degrees, the eye
// above the look-at point) when lock-on tilts it too.
struct LockOnCamera {
    std::uint32_t address{}; // the camera structure (s1)
    std::uint16_t yaw{};     // the camera's yaw now
    Vec3 look_at;
    // The player turned the camera by hand this update, in degrees, or gave
    // the game a camera command (the D-pad's turn or tilt, recentring).
    float manual_yaw{};
    bool command{};
    // The camera's pitch now, from the game's eye offset, in degrees.
    float pitch{};
    bool player_pitch{}; // the player has tilted the camera by hand
};
struct LockOnAim {
    std::uint16_t yaw{};
    std::optional<float> pitch;
};
// Nothing when there is no lock, or it has just been let go.
[[nodiscard]] std::optional<LockOnAim> lock_on_update(psprecomp::GuestMemory &memory, const LockOnCamera &camera);

// While the free camera flies (camera/free_camera.hpp) a lock is held but
// does not turn the game's camera, and taps wait.
void lock_on_suspend(bool suspended);

// Once per flip, while the game owns the follow camera.
void lock_on_frame(psprecomp::GuestMemory &memory, std::uint32_t buttons = 0, float drag_yaw = 0.0f);

// A tap is waiting for a camera update, or a lock is on: the camera driver
// must be in place for either.
[[nodiscard]] bool lock_on_wanted();

struct LockOnStatus {
    bool locked{};
    std::uint32_t target{};
};
[[nodiscard]] LockOnStatus lock_on_status();

// The locked monster's place on the game's picture, each coordinate 0..1
// from the top left, from the game's own view and projection; nothing when
// there is no lock or the monster is behind the camera. For the marker.
[[nodiscard]] std::optional<std::array<float, 2>> lock_on_marker(const psprecomp::GuestMemory &memory);

// Lets go, for tests and when the setting goes off. `why` goes to the
// trace (MHP3RD_TRACE_LOCK_ON) and, when not empty, to a note on screen.
void lock_on_release(const char *why);
void lock_on_reset();

// Why the last tap did nothing, once, for a note on screen: "" when there is
// none to show.
[[nodiscard]] std::string lock_on_take_note();

} // namespace mhp3rd::camera
