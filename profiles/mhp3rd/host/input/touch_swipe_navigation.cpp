#include "input/touch_swipe_navigation.hpp"

#include <algorithm>
#include <cmath>

namespace mhp3rd::input::touch {

void SwipeNavigation::set_enabled(bool enabled) {
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    if (!enabled_) {
        pulse_buttons_ = 0u;
        pulse_owner_ = 0u;
        for (Finger &finger : fingers_)
            if (finger.used) finger.canceled = true;
    }
}

void SwipeNavigation::set_surface(float width, float height) {
    if (!std::isfinite(width) || !std::isfinite(height) || width <= 0.0f || height <= 0.0f) {
        distance_ = 24.0f;
        return;
    }
    distance_ = std::max(24.0f, std::min(width, height) * kDistance);
}

SwipeNavigation::Finger *SwipeNavigation::find(std::uint64_t id) {
    for (Finger &finger : fingers_)
        if (finger.used && finger.id == id) return &finger;
    return nullptr;
}

const SwipeNavigation::Finger *SwipeNavigation::find(std::uint64_t id) const {
    for (const Finger &finger : fingers_)
        if (finger.used && finger.id == id) return &finger;
    return nullptr;
}

bool SwipeNavigation::finger_down(std::uint64_t id, Point at, std::uint64_t ms, bool eligible) {
    if (Finger *previous = find(id)) {
        clear_pulse(id);
        *previous = Finger{};
    }
    if (!enabled_ || !eligible || !std::isfinite(at.x) || !std::isfinite(at.y)) return false;
    for (Finger &finger : fingers_) {
        if (finger.used) continue;
        finger = Finger{id, ms, true, false, false, at};
        return true;
    }
    return false;
}

bool SwipeNavigation::finger_move(std::uint64_t id, Point at, std::uint64_t ms) {
    Finger *finger = find(id);
    if (!finger) return false;
    if (finger->canceled || finger->recognized) return true;
    if (!std::isfinite(at.x) || !std::isfinite(at.y) || ms < finger->started || ms - finger->started > kWindowMs) {
        finger->canceled = true;
        return true;
    }

    const float dx = at.x - finger->origin.x;
    const float dy = at.y - finger->origin.y;
    const float x = std::abs(dx), y = std::abs(dy);
    if (x < distance_ && y < distance_) return true;

    std::uint16_t button = 0u;
    if (x >= distance_ && x >= y * 1.25f)
        button = dx > 0.0f ? 0x20u : 0x80u;
    else if (y >= distance_ && y >= x * 1.25f)
        button = dy > 0.0f ? 0x40u : 0x10u;
    if (button != 0u) {
        pulse_buttons_ = button;
        pulse_owner_ = id;
        pulse_started_ = ms;
        finger->recognized = true;
    }
    return true;
}

bool SwipeNavigation::finger_up(std::uint64_t id, std::uint64_t ms, bool canceled) {
    Finger *finger = find(id);
    if (!finger) return false;
    if (canceled || ms < finger->started) clear_pulse(id);
    *finger = Finger{};
    return true;
}

bool SwipeNavigation::owns(std::uint64_t id) const {
    return find(id) != nullptr;
}

void SwipeNavigation::clear_pulse(std::uint64_t id) {
    if (pulse_buttons_ != 0u && pulse_owner_ == id) {
        pulse_buttons_ = 0u;
        pulse_owner_ = 0u;
    }
}

void SwipeNavigation::release_all() {
    fingers_ = {};
    pulse_buttons_ = 0u;
    pulse_owner_ = 0u;
}

std::uint16_t SwipeNavigation::buttons(std::uint64_t ms) const {
    return pulse_buttons_ != 0u && ms >= pulse_started_ && ms - pulse_started_ < kPulseMs ? pulse_buttons_ : 0u;
}

} // namespace mhp3rd::input::touch
