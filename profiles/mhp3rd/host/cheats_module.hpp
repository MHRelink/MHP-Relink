#pragma once

#include "psprecomp/function_registration.hpp"

#include <cstddef>
#include <cstdint>

namespace psprecomp {
class Elf32Image;
}
namespace mhp3rd::game {
class Ram;
}

// This facade stays available when the optional cheats implementation is removed.
namespace mhp3rd::cheats {

class RuntimeSession {
public:
#if defined(MHP3RD_CHEATS)
    RuntimeSession(psprecomp::Runtime &runtime, const psprecomp::Elf32Image &elf, std::uint32_t load_base);
    ~RuntimeSession();
#else
    RuntimeSession(psprecomp::Runtime &, const psprecomp::Elf32Image &, std::uint32_t) {}
#endif
    RuntimeSession(const RuntimeSession &) = delete;
    RuntimeSession &operator=(const RuntimeSession &) = delete;
};

#if defined(MHP3RD_CHEATS)
void observe_code_registration(psprecomp::Runtime &, std::uint32_t, psprecomp::RegisteredFunction, std::string_view);
void protect_native_code(std::uint32_t address, std::size_t bytes);
void sync_overlay_code(const game::Ram &ram);
[[nodiscard]] bool apply_frame(game::Ram &ram, std::uint32_t buttons, bool allowed);
#else
inline void observe_code_registration(
    psprecomp::Runtime &, std::uint32_t, psprecomp::RegisteredFunction, std::string_view) {}
inline void protect_native_code(std::uint32_t, std::size_t) {}
inline void sync_overlay_code(const game::Ram &) {}
[[nodiscard]] inline bool apply_frame(game::Ram &, std::uint32_t, bool) {
    return false;
}
#endif

} // namespace mhp3rd::cheats
