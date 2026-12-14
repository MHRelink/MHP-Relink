#include "cheats_module.hpp"
#include "game/guest_ram.hpp"
#include "psprecomp/code_override.hpp"
#include "psprecomp/elf32.hpp"
#include "psprecomp/runtime.hpp"
#if defined(MHP3RD_CHEATS)
#include "cheats/cwcheat.hpp"
#endif

#include <filesystem>
#include <iostream>
#include <utility>
#include <vector>

namespace mhp3rd::install {
std::filesystem::path user_data_directory() {
    return {};
}
} // namespace mhp3rd::install

namespace {
constexpr std::uint32_t kCode = 0x08804000u;
int failures{};

void check(bool condition, const char *message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

psprecomp::Elf32Image executable() {
    std::vector<std::uint8_t> bytes(180u);
    const auto word = [&](std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0u; byte < 4u; ++byte)
            bytes[offset + byte] = static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    bytes[0] = 0x7Fu;
    bytes[1] = 'E';
    bytes[2] = 'L';
    bytes[3] = 'F';
    bytes[4] = bytes[5] = 1u;
    bytes[16] = 2u;
    bytes[18] = 8u;
    word(28u, 52u);
    bytes[42] = 32u;
    bytes[44] = 3u;
    for (std::size_t i = 0u; i < 3u; ++i) {
        const std::size_t segment = 52u + i * 32u;
        word(segment, i == 2u ? 4u : 1u);
        word(segment + 4u, 148u);
        word(segment + 8u, kCode + static_cast<std::uint32_t>(i) * 0x100u);
        word(segment + 16u, 16u);
        word(segment + 20u, 32u);
        word(segment + 24u, i == 1u ? 6u : 5u);
    }
    return psprecomp::Elf32Image::from_bytes(std::move(bytes), "public module fixture");
}

void compiled(psprecomp::Runtime &, psprecomp::AllegrexContext &cpu) {
    cpu.gpr[2] = 7u;
    cpu.pc = cpu.gpr[31];
}
} // namespace

int main() {
    const auto elf = executable();
    psprecomp::Runtime runtime(64u * 1024u * 1024u);
    mhp3rd::game::GuestRam ram(runtime.memory());
    ram.store32(kCode, 0x24020007u);
    ram.store32(kCode + 8u, 0x12345678u);
    {
        mhp3rd::cheats::RuntimeSession module(runtime, elf, kCode);
        {
            psprecomp::FunctionRegistrationScope observer(runtime, &mhp3rd::cheats::observe_code_registration);
            runtime.register_function(kCode, &compiled, "recomp_unit_public");
            runtime.register_function(kCode + 8u, &compiled, "host import");
        }
        mhp3rd::cheats::protect_native_code(kCode, 16u);
        mhp3rd::cheats::sync_overlay_code(ram);
#if defined(MHP3RD_CHEATS)
        check(mhp3rd::cheats::parse("_C1 Public module fixture\n_L 0x20004000 0x24020009\n"
                                    "_L 0x00004100 0x0000005A\n_C1 Protected host import\n_L 0x20004008 0x00000000\n",
                  mhp3rd::cheats::active_file()),
            "synthetic cheat source parses");
        check(!mhp3rd::cheats::apply_frame(ram, 0u, true) && ram.load32(kCode) == 0x24020009u &&
                ram.load8(kCode + 0x100u) == 0x5Au && ram.load32(kCode + 8u) == 0x12345678u &&
                psprecomp::g_runtime_code_override_active,
            "module applies code and data at a frame boundary while preserving host imports");
        check(mhp3rd::cheats::apply_frame(ram, 0u, false) && ram.load32(kCode) == 0x24020007u &&
                ram.load8(kCode + 0x100u) == 0x5Au && !psprecomp::g_runtime_code_override_active,
            "online restriction restores executable bytes and disables code interception");
        check(!mhp3rd::cheats::apply_frame(ram, 0u, false), "restoration is reported only once");
        check(!mhp3rd::cheats::apply_frame(ram, 0u, true) && psprecomp::g_runtime_code_override_active,
            "allowed play can reapply the module after the online restriction");
#else
        check(!mhp3rd::cheats::apply_frame(ram, 0u, true) && !mhp3rd::cheats::apply_frame(ram, 0u, false) &&
                ram.load32(kCode) == 0x24020007u && ram.load32(kCode + 8u) == 0x12345678u &&
                !psprecomp::g_runtime_code_override_active,
            "disabled facade preserves guest code and leaves runtime dispatch untouched");
#endif
    }
    check(!psprecomp::g_runtime_code_override_active, "destroying the module releases its runtime hooks");
    psprecomp::AllegrexContext cpu;
    cpu.gpr[31] = kCode + 0x1000u;
    check(runtime.invoke_isolated_aot(kCode, cpu) && cpu.gpr[2] == 7u,
        "ordinary compiled execution works after the module exits");
    return failures == 0 ? 0 : 1;
}
