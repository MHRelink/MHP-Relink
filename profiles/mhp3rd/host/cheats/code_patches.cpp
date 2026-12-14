#include "cheats/code_patches.hpp"

#include "mhp3rd_profile.hpp"
#include "psprecomp/code_override.hpp"
#include "psprecomp/interpreter.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace mhp3rd::cheats {
namespace {
CodePatches *active{};

bool overlaps(std::uint32_t begin, std::uint64_t end, std::uint32_t other_begin, std::uint64_t other_end) {
    return begin < other_end && other_begin < end;
}
} // namespace

CodePatches &code_patches() {
    static CodePatches patches;
    return patches;
}

CodePatches::~CodePatches() {
    if (active == this) active = nullptr;
}

void CodePatches::bind(psprecomp::Runtime &runtime) {
    runtime_ = &runtime;
    active = this;
    enabled_ = std::getenv("MHP3RD_NO_CODE_CHEATS") == nullptr;
    psprecomp::set_code_override_handler(runtime, bytes_.empty() ? nullptr : &override_code);
}

void CodePatches::clear_ranges() {
    if (runtime_ != nullptr) psprecomp::set_code_override_handler(*runtime_, nullptr);
    if (active == this) active = nullptr;
    ranges_.clear();
    protected_.clear();
    native_.clear();
    overlays_.clear();
    bytes_.clear();
    runtime_ = nullptr;
    source_ = 0u;
    restored_ = false;
}

void CodePatches::add_executable_range(std::uint32_t address, std::size_t bytes) {
    const std::uint64_t end = static_cast<std::uint64_t>(address) + bytes;
    if (bytes != 0u && end <= std::numeric_limits<std::uint32_t>::max())
        ranges_.push_back({address, static_cast<std::uint32_t>(end)});
}

void CodePatches::protect_range(std::uint32_t address, std::size_t bytes) {
    const std::uint64_t end = static_cast<std::uint64_t>(address) + bytes;
    if (bytes != 0u && end <= std::numeric_limits<std::uint32_t>::max())
        protected_.push_back({address, static_cast<std::uint32_t>(end)});
}

void CodePatches::add_native_range(std::uint32_t address, std::size_t bytes) {
    const std::uint64_t end = static_cast<std::uint64_t>(address) + bytes;
    if (bytes != 0u && end <= std::numeric_limits<std::uint32_t>::max())
        native_.push_back({address, static_cast<std::uint32_t>(end)});
}

void CodePatches::sync_overlays(const game::Ram &ram) {
    std::vector<Overlay> loaded;
    for (std::size_t i = 0u; i + 1u < std::size(kOverlaySlots); ++i) {
        const std::uint32_t base = kOverlaySlots[i];
        if (!ram.contains(base, 64u) || ram.load32(base) != 0x336F574Du || ram.load32(base + 8u) != base) continue;
        const std::uint32_t size = ram.load32(base + 12u);
        if (size == 0u || size > 0x0C000000u - base - 64u || !ram.contains(base + 64u, size)) continue;
        Overlay image{base, base + 64u + size, {}};
        for (std::uint32_t byte = 0u; byte < 64u; ++byte) image.header[byte] = ram.load8(base + byte);
        loaded.push_back(image);
    }
    for (const Overlay &old : overlays_) {
        const bool same = std::any_of(loaded.begin(), loaded.end(),
            [&](const Overlay &image) { return old.base == image.base && old.header == image.header; });
        if (same) continue;
        // A new image owns the slot: never restore bytes from the old image.
        bytes_.erase(bytes_.lower_bound(old.base), bytes_.lower_bound(old.end));
        std::erase_if(
            protected_, [&](const Range &range) { return overlaps(range.begin, range.end, old.base, old.end); });
    }
    overlays_ = std::move(loaded);
}

bool CodePatches::writable(std::uint32_t address, std::size_t bytes) const {
    const std::uint64_t end = static_cast<std::uint64_t>(address) + bytes;
    if (bytes == 0u || end > 0x0C000000u || address < 0x08800000u) return false;
    if (address < 0x08804000u && !(address >= kCheatScratchBegin && end <= kCheatScratchEnd)) return false;
    for (const Range &range : protected_)
        if (overlaps(address, end, range.begin, range.end)) return false;
    for (std::size_t i = 0u; i + 1u < std::size(kOverlaySlots); ++i)
        if (overlaps(address, end, kOverlaySlots[i], kOverlaySlots[i] + 64u)) return false;
    return true;
}

bool CodePatches::executable(std::uint32_t address) const {
    if (address >= kCheatScratchBegin && address < kCheatScratchEnd) return true;
    for (const Range &range : ranges_)
        if (address >= range.begin && address < range.end) return true;
    for (const Overlay &image : overlays_)
        if (address >= image.base + 64u && address < image.end) return true;
    return false;
}

void CodePatches::reconcile(game::Ram &ram, std::uint64_t source, std::span<const std::uint8_t> enabled) {
    sync_overlays(ram);
    for (auto it = bytes_.begin(); it != bytes_.end();) {
        const std::uint32_t address = it->first;
        Byte &byte = it->second;
        if (!ram.contains(address, 1u)) {
            it = bytes_.erase(it);
            continue;
        }
        if (ram.load8(address) != byte.last) {
            byte.baseline = byte.last = ram.load8(address);
            byte.owners.clear();
        }
        bool changed = false;
        for (auto owner = byte.owners.begin(); owner != byte.owners.end();) {
            if (!enabled_ || source != source_ || owner->first >= enabled.size() || enabled[owner->first] == 0u) {
                owner = byte.owners.erase(owner);
                changed = true;
            } else
                ++owner;
        }
        const std::uint8_t value = byte.owners.empty() ? byte.baseline : byte.owners.rbegin()->second;
        if (changed && byte.last != value) {
            ram.store8(address, value);
            byte.last = value;
            restored_ = true;
        }
        if (byte.owners.empty() && byte.last == byte.original)
            it = bytes_.erase(it);
        else
            ++it;
    }
    source_ = source;
    if (runtime_ != nullptr) psprecomp::set_code_override_handler(*runtime_, bytes_.empty() ? nullptr : &override_code);
}

void CodePatches::write(game::Ram &ram, std::size_t owner, std::uint32_t address, std::uint8_t value) {
    if (!writable(address, 1u) || !ram.contains(address, 1u)) return;
    if (!executable(address)) {
        ram.store8(address, value);
        return;
    }
    if (!enabled_ || runtime_ == nullptr) return;
    const std::uint8_t before = ram.load8(address);
    auto previous = bytes_.find(address);
    if (previous != bytes_.end() && previous->second.last != before) {
        previous->second.baseline = previous->second.last = before;
        previous->second.owners.clear();
    }
    auto [it, inserted] = bytes_.try_emplace(address, Byte{before, before, before, {}});
    (void)inserted;
    Byte &byte = it->second;
    byte.owners[owner] = value;
    byte.last = value;
    ram.store8(address, value);
    psprecomp::set_code_override_handler(*runtime_, &override_code);
}

bool CodePatches::modified(std::uint32_t begin, std::uint32_t end) const {
    for (auto it = bytes_.lower_bound(begin); it != bytes_.end() && it->first < end; ++it)
        if (it->second.last != it->second.original) return true;
    return false;
}

bool CodePatches::take_restored() {
    const bool restored = restored_;
    restored_ = false;
    return restored;
}

bool CodePatches::dispatch(psprecomp::Runtime &runtime, std::uint32_t pc) {
    pc = psprecomp::GuestMemory::canonical(pc);
    return active == nullptr || pc < active->interpreting_.begin || pc >= active->interpreting_.end ||
        !runtime.is_generated_function(pc);
}

bool CodePatches::invoke(
    psprecomp::Runtime &runtime, psprecomp::AllegrexContext &ctx, std::uint32_t begin, std::uint32_t end) {
    begin = psprecomp::GuestMemory::canonical(begin);
    end = psprecomp::GuestMemory::canonical(end);
    if (end - begin == 4u) {
        for (const Range &range : native_)
            if (begin == range.begin) end = range.end;
    }
    if (!modified(begin, end)) return false;
    const Range previous = interpreting_;
    interpreting_ = {begin, end};
    (void)psprecomp::interpret_allegrex(runtime, ctx, 0u, &dispatch);
    interpreting_ = previous;
    return true;
}

bool CodePatches::override_code(
    psprecomp::Runtime &runtime, psprecomp::AllegrexContext &ctx, std::uint32_t begin, std::uint32_t end) {
    return active != nullptr && active->runtime_ == &runtime && active->invoke(runtime, ctx, begin, end);
}

} // namespace mhp3rd::cheats
