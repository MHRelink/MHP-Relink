#pragma once

#include <cstdint>

namespace psprecomp {
class Runtime;
struct AllegrexContext;

// Generated modules share the host's flag; inactive code keeps its direct AOT path.
#if defined(_WIN32) && defined(PSPRECOMP_IMPORT_HOST_SYMBOLS)
__declspec(dllimport) extern bool g_runtime_code_override_active;
#else
extern bool g_runtime_code_override_active;
#endif

// Return true after executing current guest instructions instead of the supplied
// compiled range. A handler belongs to one Runtime and runs on its guest thread.
using CodeOverrideHandler = bool (*)(Runtime &, AllegrexContext &, std::uint32_t begin, std::uint32_t end);
void set_code_override_handler(Runtime &runtime, CodeOverrideHandler handler) noexcept;
[[nodiscard]] bool invoke_code_override(Runtime &runtime, AllegrexContext &ctx, std::uint32_t begin, std::uint32_t end);
} // namespace psprecomp
