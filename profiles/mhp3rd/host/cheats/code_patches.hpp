#pragma once

#include "game/guest_ram.hpp"
#include "psprecomp/function_registration.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace mhp3rd::cheats {

// The remaining bootstrap window stays reserved, including all host stubs.
inline constexpr std::uint32_t kCheatScratchBegin = 0x08802800u;
inline constexpr std::uint32_t kCheatScratchEnd = 0x08803000u;

class CodePatches {
public:
    ~CodePatches();
    void bind(psprecomp::Runtime &runtime);
    void clear_ranges();
    void add_executable_range(std::uint32_t address, std::size_t bytes);
    void protect_range(std::uint32_t address, std::size_t bytes);
    void add_native_range(std::uint32_t address, std::size_t bytes);
    void sync_overlays(const game::Ram &ram);
    void reconcile(game::Ram &ram, std::uint64_t source, std::span<const std::uint8_t> enabled);
    [[nodiscard]] bool writable(std::uint32_t address, std::size_t bytes) const;
    void write(game::Ram &ram, std::size_t owner, std::uint32_t address, std::uint8_t value);
    [[nodiscard]] bool modified(std::uint32_t begin, std::uint32_t end) const;
    [[nodiscard]] bool take_restored();
    void set_enabled(bool enabled) { enabled_ = enabled; }

private:
    struct Range {
        std::uint32_t begin;
        std::uint32_t end;
    };
    struct Overlay {
        std::uint32_t base;
        std::uint32_t end;
        std::array<std::uint8_t, 64> header;
    };
    struct Byte {
        std::uint8_t original;
        std::uint8_t baseline;
        std::uint8_t last;
        std::map<std::size_t, std::uint8_t> owners;
    };
    [[nodiscard]] bool executable(std::uint32_t address) const;
    bool invoke(psprecomp::Runtime &runtime, psprecomp::AllegrexContext &ctx, std::uint32_t begin, std::uint32_t end);
    static bool override_code(psprecomp::Runtime &, psprecomp::AllegrexContext &, std::uint32_t, std::uint32_t);
    static bool dispatch(psprecomp::Runtime &, std::uint32_t);
    std::vector<Range> ranges_;
    std::vector<Range> protected_;
    std::vector<Range> native_;
    std::vector<Overlay> overlays_;
    std::map<std::uint32_t, Byte> bytes_;
    std::uint64_t source_{};
    bool enabled_{true};
    bool restored_{};
    psprecomp::Runtime *runtime_{};
    Range interpreting_{};
};

CodePatches &code_patches();

} // namespace mhp3rd::cheats
