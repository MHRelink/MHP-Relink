#pragma once

#include "input/touch_controls.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace mhp3rd::input::touch {

// One cardinal D-pad pulse from a short swipe that starts in an unclaimed
// touch area. The caller decides when a game interface is open and which
// screen area has no other touch control.
class SwipeNavigation {
public:
    static constexpr float kDistance = 0.075f;
    static constexpr std::uint64_t kWindowMs = 400u;
    static constexpr std::uint64_t kPulseMs = 130u;

    void set_enabled(bool enabled);
    void set_surface(float width, float height);
    [[nodiscard]] bool finger_down(std::uint64_t id, Point at, std::uint64_t ms, bool eligible);
    [[nodiscard]] bool finger_move(std::uint64_t id, Point at, std::uint64_t ms);
    [[nodiscard]] bool finger_up(std::uint64_t id, std::uint64_t ms, bool canceled = false);
    [[nodiscard]] bool owns(std::uint64_t id) const;
    void release_all();
    [[nodiscard]] std::uint16_t buttons(std::uint64_t ms) const;

private:
    struct Finger {
        std::uint64_t id{}, started{};
        bool used{}, canceled{}, recognized{};
        Point origin{};
    };
    static constexpr std::size_t kFingers = 10u;
    [[nodiscard]] Finger *find(std::uint64_t id);
    [[nodiscard]] const Finger *find(std::uint64_t id) const;
    void clear_pulse(std::uint64_t id);

    bool enabled_{};
    float distance_{24.0f};
    std::array<Finger, kFingers> fingers_{};
    std::uint64_t pulse_started_{}, pulse_owner_{};
    std::uint16_t pulse_buttons_{};
};

} // namespace mhp3rd::input::touch
