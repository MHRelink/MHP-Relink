#pragma once

#include "psprecomp/elf32.hpp"
#include "psprecomp/runtime.hpp"

#include <cstdint>
#include <filesystem>
#include <iterator>

namespace mhp3rd {

inline constexpr std::uint32_t kLoadBase = psprecomp::kDefaultPspUserLoadBase;
inline constexpr std::uint32_t kGuestRamBytes = 32u * 1024u * 1024u;

// Overlay slots in the ULJM-05500 EBOOT.BIN section table; the last address
// is the end of its PT_LOAD image and bounds the final slot.
inline constexpr std::uint32_t kOverlaySlots[] = {
    0x09A5A580u, // task overlays
    0x09C14280u, // demo_sub, game_sub
    0x09D15100u, // em* monster overlays
    0x09D5DF80u, // stage overlays
    0x09D60400u, // end of the load image
};

struct ProfilePaths {
    std::filesystem::path disc_image;   // UMD ISO; empty disables disc0:
    std::filesystem::path memory_stick; // host directory backing ms0:
};

// Installs the kernel and HLE modules, binds logging stubs for the remaining
// imports (unless MHP3RD_STRICT_HLE is set) and prepares the loader thread
// that runs module_start.
void install_profile(psprecomp::Runtime &runtime, const psprecomp::Elf32Image &elf, const ProfilePaths &paths);

// The host directory that backs ms0:, where the game's saves live under
// PSP/SAVEDATA. This is the only place that decides it; the rest of the host
// receives the result, so moving saves to a per-user location changes only
// this function.
[[nodiscard]] std::filesystem::path memory_stick_directory(const std::filesystem::path &game_dir);

} // namespace mhp3rd
