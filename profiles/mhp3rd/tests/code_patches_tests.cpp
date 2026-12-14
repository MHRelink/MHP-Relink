#include "cheats/code_patches.hpp"
#include "cheats/cwcheat.hpp"

#include "mhp3rd_profile.hpp"
#include "psprecomp/code_override.hpp"
#include "psprecomp/runtime.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <filesystem>

namespace mhp3rd::install {
std::filesystem::path user_data_directory() {
    return {};
}
} // namespace mhp3rd::install

namespace {
using mhp3rd::cheats::CodePatches;
using mhp3rd::game::GuestRam;
using psprecomp::AllegrexContext;
using psprecomp::Runtime;
constexpr std::uint32_t kMain = 0x08804000u;
constexpr std::uint32_t kExit = kMain + 0x4000u;
constexpr std::uint32_t kNative = kMain + 0x100u;
constexpr std::uint32_t kDelay = kMain + 0x200u;
constexpr std::uint64_t kSource = 11u;
constexpr std::array<std::uint8_t, 2> kBoth{1u, 1u};
constexpr std::array<std::uint8_t, 2> kNeither{0u, 0u};
int failures{};

void check(bool condition, const char *message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

struct Fixture {
    Runtime runtime{64u * 1024u * 1024u};
    GuestRam ram{runtime.memory()};
    CodePatches patches;

    Fixture() {
        patches.bind(runtime);
        patches.add_executable_range(kMain, 0x4000u);
        patches.reconcile(ram, kSource, kBoth);
    }
    ~Fixture() { psprecomp::set_code_override_handler(runtime, nullptr); }

    void word(std::size_t owner, std::uint32_t address, std::uint32_t value) {
        for (unsigned byte = 0u; byte < 4u; ++byte)
            patches.write(ram, owner, address + byte, static_cast<std::uint8_t>(value >> (byte * 8u)));
    }
};

void test_owners_and_conditions() {
    Fixture f;
    f.ram.store8(kMain, 0x10u);
    f.patches.write(f.ram, 0u, kMain, 0x20u);
    f.patches.write(f.ram, 1u, kMain, 0x30u);
    check(f.ram.load8(kMain) == 0x30u && f.patches.modified(kMain, kMain + 1u),
        "later owner wins an overlapping instruction byte");
    f.patches.reconcile(f.ram, kSource, kBoth);
    check(f.ram.load8(kMain) == 0x30u, "a condition that stops writing does not undo a previous instruction patch");
    const std::array<std::uint8_t, 2> earlier{1u, 0u};
    f.patches.reconcile(f.ram, kSource, earlier);
    check(f.ram.load8(kMain) == 0x20u && f.patches.take_restored() && !f.patches.take_restored(),
        "disabling the later owner reveals the earlier patch and consumes the restore notification");
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load8(kMain) == 0x10u && !f.patches.modified(kMain, kMain + 1u),
        "disabling the final owner restores the original byte");

    f.patches.write(f.ram, 0u, kMain, 0x40u);
    f.patches.write(f.ram, 1u, kMain, 0x50u);
    const std::array<std::uint8_t, 2> later{0u, 1u};
    f.patches.reconcile(f.ram, kSource, later);
    check(f.ram.load8(kMain) == 0x50u, "disabling an obscured owner preserves the later patch");
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load8(kMain) == 0x10u, "either disable order retains the original baseline");
}

void test_external_writes_and_source_change() {
    Fixture f;
    f.ram.store8(kMain, 0x11u);
    f.patches.write(f.ram, 0u, kMain, 0x22u);
    f.ram.store8(kMain, 0x33u);
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load8(kMain) == 0x33u && f.patches.modified(kMain, kMain + 1u),
        "disable preserves a game-written instruction and keeps its AOT override active");

    f.patches.write(f.ram, 0u, kMain, 0x44u);
    f.ram.store8(kMain, 0x55u);
    f.patches.write(f.ram, 0u, kMain, 0x66u);
    f.patches.reconcile(f.ram, kSource + 1u, kBoth);
    check(f.ram.load8(kMain) == 0x55u && f.patches.modified(kMain, kMain + 1u),
        "a replaced cheat file restores the current game's baseline but retains safe interpretation");

    f.patches.write(f.ram, 0u, kMain, 0x77u);
    f.patches.set_enabled(false);
    f.patches.reconcile(f.ram, kSource + 1u, kBoth);
    f.patches.write(f.ram, 0u, kMain, 0x88u);
    check(f.ram.load8(kMain) == 0x55u && psprecomp::g_runtime_code_override_active,
        "the instruction-cheat off switch restores its bytes and retains routing for changed game code");
    f.patches.write(f.ram, 0u, kExit + 4u, 0x99u);
    check(f.ram.load8(kExit + 4u) == 0x99u, "the instruction-cheat off switch preserves ordinary data writes");
}

void test_bounds_and_protected_memory() {
    Fixture f;
    using namespace mhp3rd::cheats;
    check(!f.patches.writable(0x08800000u, 4u) && !f.patches.writable(kCheatScratchBegin - 1u, 2u) &&
            f.patches.writable(kCheatScratchBegin, kCheatScratchEnd - kCheatScratchBegin) &&
            !f.patches.writable(kCheatScratchEnd - 1u, 2u) && !f.patches.writable(kCheatScratchEnd, 1u),
        "only the explicitly reserved cheat scratch window is writable below the game image");
    check(!f.patches.writable(kMain, 0u) && !f.patches.writable(0xFFFFFFFFu, 4u) &&
            !f.patches.writable(0x0C000000u, 1u) && !f.patches.writable(0x087FFFFFu, 1u),
        "empty, overflowing and out-of-user-RAM writes are rejected");
    f.patches.protect_range(kMain + 4u, 8u);
    check(f.patches.writable(kMain, 4u) && !f.patches.writable(kMain + 3u, 2u) &&
            !f.patches.writable(kMain + 11u, 2u) && f.patches.writable(kMain + 12u, 1u),
        "import protection rejects every overlap and accepts exact adjacent boundaries");
    f.patches.write(f.ram, 0u, kMain + 4u, 0xAAu);
    f.patches.write(f.ram, 0u, 0x0C000000u, 0xBBu);
    check(f.ram.load8(kMain + 4u) == 0u, "protected writes leave host-owned bytes unchanged");
    f.patches.write(f.ram, 0u, kCheatScratchBegin, 0xCCu);
    check(f.patches.modified(kCheatScratchBegin, kCheatScratchBegin + 1u), "scratch instructions are tracked");
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load8(kCheatScratchBegin) == 0u, "scratch instructions restore with their owner");
}

void overlay_header(GuestRam &ram, std::uint32_t base, std::uint32_t identity, std::uint32_t code_size) {
    ram.store32(base, 0x336F574Du);
    ram.store32(base + 4u, identity);
    ram.store32(base + 8u, base);
    ram.store32(base + 12u, code_size);
    ram.store32(base + 16u, 0x20u);
}

void test_overlay_identity_and_sections() {
    Fixture f;
    const std::uint32_t base = mhp3rd::kOverlaySlots[0];
    const std::uint32_t code = base + 64u;
    const std::uint32_t data = code + 0x20u;
    overlay_header(f.ram, base, 1u, 0x20u);
    f.ram.store8(code, 0x11u);
    f.patches.sync_overlays(f.ram);
    check(!f.patches.writable(base, 1u) && !f.patches.writable(code - 1u, 2u),
        "overlay identity headers remain protected");
    f.patches.write(f.ram, 0u, code, 0x22u);
    f.patches.write(f.ram, 0u, data, 0x33u);
    check(f.patches.modified(code, data) && !f.patches.modified(data, data + 1u),
        "unaligned overlay code is tracked independently of its mutable data section");
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load8(code) == 0x11u && f.ram.load8(data) == 0x33u,
        "disabling an overlay instruction patch preserves data changes");

    f.patches.write(f.ram, 0u, code, 0x44u);
    overlay_header(f.ram, base, 2u, 0x20u);
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load8(code) == 0x44u && !f.patches.modified(code, data),
        "a new overlay identity discards old ownership even if replacement bytes equal the old patch");
    f.patches.write(f.ram, 0u, code, 0x55u);
    f.ram.store32(base, 0u);
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load8(code) == 0x55u && !f.patches.modified(code, data),
        "an unloaded overlay never receives old restoration bytes");
}

void exit_function(Runtime &, AllegrexContext &) {}

void generated_function(Runtime &runtime, AllegrexContext &cpu) {
    if (psprecomp::g_runtime_code_override_active && psprecomp::invoke_code_override(runtime, cpu, kMain, kMain + 16u))
        return;
    cpu.gpr[2] = 4u;
    cpu.pc = cpu.gpr[31];
}

void host_wrapper(Runtime &runtime, AllegrexContext &cpu) {
    const Runtime::RecompiledFunction saved_original = &generated_function;
    saved_original(runtime, cpu);
}

void native_function(Runtime &, AllegrexContext &cpu) {
    cpu.gpr[2] = 99u;
    cpu.pc = cpu.gpr[31];
}

void delay_function(Runtime &runtime, AllegrexContext &cpu) {
    if (psprecomp::g_runtime_code_override_active &&
        psprecomp::invoke_code_override(runtime, cpu, kDelay, kDelay + 12u))
        return;
    cpu.gpr[2] = 3u;
    cpu.pc = cpu.gpr[31];
}

void install_leaf(Fixture &f, std::uint32_t address, Runtime::RecompiledFunction function) {
    f.ram.store32(address, 0x24020003u);
    f.ram.store32(address + 4u, 0x24420001u);
    f.ram.store32(address + 8u, 0x03E00008u);
    f.ram.store32(address + 12u, 0u);
    for (std::uint32_t offset = 0u; offset < 16u; offset += 4u)
        f.runtime.register_function(address + offset, function, "recomp_unit_synthetic");
    f.runtime.register_function(kExit, &exit_function, "synthetic return boundary");
}

void test_execution_and_saved_original() {
    Fixture f;
    install_leaf(f, kMain, &generated_function);
    AllegrexContext cpu;
    cpu.gpr[31] = kExit;
    check(f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 4u, "clean code retains the compiled path");
    f.word(0u, kMain + 4u, 0x24420007u);
    check(f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 10u && cpu.pc == kExit,
        "a mid-unit instruction patch executes current RAM rather than the compiled constant");
    f.runtime.register_function(kMain, &host_wrapper, "synthetic host wrapper");
    check(f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 10u,
        "a host wrapper's saved generated pointer still reaches the unit guard");
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 4u && !psprecomp::g_runtime_code_override_active,
        "disable restores guest instructions and the inactive compiled route");
}

void test_cwcheat_integration() {
    Fixture f;
    install_leaf(f, kMain, &generated_function);
    mhp3rd::cheats::CheatFile file;
    check(mhp3rd::cheats::parse("_S NPJB40001\n_C1 instruction patch\n_L 0x20004004 0x24420007\n", file),
        "parses a CWCheat instruction write");
    check(mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches) == 1u,
        "the normal CWCheat executor sends instruction writes through code-patch tracking");
    AllegrexContext cpu;
    cpu.gpr[31] = kExit;
    check(f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 10u,
        "an imported CWCheat line changes the actual generated game's result");
    file.entries[0].enabled = false;
    (void)mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches);
    cpu = {};
    cpu.gpr[31] = kExit;
    check(f.ram.load32(kMain + 4u) == 0x24420001u && f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 4u,
        "disabling an imported CWCheat restores the original instruction and AOT result");
}

void test_cwcheat_conditional_lifetime() {
    Fixture f;
    install_leaf(f, kMain, &generated_function);
    mhp3rd::cheats::CheatFile file;
    check(mhp3rd::cheats::parse("_C1 conditional patch\n_L 0xD0008004 0x00000001\n_L 0x20004004 0x24420007\n", file),
        "parses a conditional instruction patch");
    (void)mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches);
    check(f.ram.load32(kMain + 4u) == 0x24420001u && !f.patches.modified(kMain, kMain + 16u),
        "a false condition cannot enable instruction routing before the first write");
    f.ram.store16(kExit + 4u, 1u);
    (void)mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches);
    check(f.ram.load32(kMain + 4u) == 0x24420007u && f.patches.modified(kMain, kMain + 16u),
        "a true condition applies the instruction patch");
    f.ram.store16(kExit + 4u, 0u);
    (void)mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches);
    AllegrexContext cpu;
    cpu.gpr[31] = kExit;
    check(f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 10u,
        "a later false condition preserves the previously patched execution result");
    (void)mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches, false);
    check(f.ram.load32(kMain + 4u) == 0x24420001u && !f.patches.modified(kMain, kMain + 16u),
        "online-session suppression restores conditional instruction patches");
    f.ram.store16(kExit + 4u, 1u);
    (void)mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches);
    mhp3rd::cheats::CheatFile replacement;
    check(mhp3rd::cheats::parse("_C1 replacement data\n_L 0x20008008 0x12345678\n", replacement),
        "parses a replacement cheat file");
    (void)mhp3rd::cheats::execute(replacement, f.ram, 0u, &f.patches);
    check(f.ram.load32(kMain + 4u) == 0x24420001u && f.ram.load32(kExit + 8u) == 0x12345678u &&
            !f.patches.modified(kMain, kMain + 16u),
        "file replacement restores old instructions while executing the new file's data write");
}

void test_cwcheat_write_forms() {
    Fixture f;
    mhp3rd::cheats::CheatFile file;
    check(mhp3rd::cheats::parse("_C1 byte\n_L 0x00004100 0x0000005A\n"
                                "_C1 halfword\n_L 0x10004102 0x00001234\n"
                                "_C1 repeated words\n_L 0x40004104 0x00020001\n_L 0x11223344 0x00000001\n"
                                "_C1 repeated bytes\n_L 0x80004110 0x00020002\n_L 0x00000007 0x00000002\n"
                                "_C1 repeated halfwords\n_L 0x80004114 0x00020001\n_L 0x10001234 0x00000001\n"
                                "_C1 copied instructions\n_L 0x50008020 0x00000004\n_L 0x00004120 0x00000000\n",
              file),
        "parses every supported direct, repeated and copied instruction write form");
    f.ram.store32(kExit + 0x20u, 0xAABBCCDDu);
    check(mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches) == 6u,
        "all supported write forms execute through instruction tracking");
    check(f.ram.load8(kMain + 0x100u) == 0x5Au && f.ram.load16(kMain + 0x102u) == 0x1234u &&
            f.ram.load32(kMain + 0x104u) == 0x11223344u && f.ram.load32(kMain + 0x108u) == 0x11223345u &&
            f.ram.load8(kMain + 0x110u) == 7u && f.ram.load8(kMain + 0x112u) == 9u &&
            f.ram.load16(kMain + 0x114u) == 0x1234u && f.ram.load16(kMain + 0x116u) == 0x1235u &&
            f.ram.load32(kMain + 0x120u) == 0xAABBCCDDu,
        "instruction write forms preserve their independent byte widths, steps and copied source");
    check(f.patches.modified(kMain + 0x100u, kMain + 0x101u) && f.patches.modified(kMain + 0x102u, kMain + 0x104u) &&
            f.patches.modified(kMain + 0x104u, kMain + 0x10Cu) && f.patches.modified(kMain + 0x110u, kMain + 0x113u) &&
            f.patches.modified(kMain + 0x114u, kMain + 0x118u) && f.patches.modified(kMain + 0x120u, kMain + 0x124u),
        "every write form marks its destination instructions as modified");
    for (auto &entry : file.entries) entry.enabled = false;
    (void)mhp3rd::cheats::execute(file, f.ram, 0u, &f.patches);
    check(f.ram.load32(kMain + 0x100u) == 0u && f.ram.load32(kMain + 0x104u) == 0u &&
            f.ram.load32(kMain + 0x108u) == 0u && f.ram.load32(kMain + 0x110u) == 0u &&
            f.ram.load32(kMain + 0x114u) == 0u && f.ram.load32(kMain + 0x120u) == 0u &&
            !f.patches.modified(kMain, kExit),
        "all instruction write forms restore their complete destinations when disabled");
    check(f.ram.load32(kExit + 0x20u) == 0xAABBCCDDu, "copy restoration leaves the source data untouched");
}

void test_native_and_delay_slot() {
    Fixture f;
    install_leaf(f, kNative, &native_function);
    f.patches.add_native_range(kNative, 16u);
    f.runtime.register_native_fast_path(kNative, &native_function);
    f.word(0u, kNative + 4u, 0x24420009u);
    AllegrexContext cpu;
    cpu.pc = kNative;
    cpu.gpr[31] = kExit;
    f.runtime.invoke_native_fast_path(kNative, cpu);
    check(cpu.gpr[2] == 12u && cpu.pc == kExit,
        "a modified native leaf executes guest code before the native replacement");
    f.patches.reconcile(f.ram, kSource, kNeither);
    cpu.pc = kNative;
    f.runtime.invoke_native_fast_path(kNative, cpu);
    check(cpu.gpr[2] == 99u, "restoring a native leaf re-enables its original native replacement");

    f.ram.store32(kDelay, 0x24020002u);
    f.ram.store32(kDelay + 4u, 0x03E00008u);
    f.ram.store32(kDelay + 8u, 0x24420001u);
    for (std::uint32_t offset = 0u; offset < 12u; offset += 4u)
        f.runtime.register_function(kDelay + offset, &delay_function, "recomp_unit_delay");
    f.word(0u, kDelay + 8u, 0x24420009u);
    cpu.pc = kDelay;
    delay_function(f.runtime, cpu);
    check(cpu.gpr[2] == 11u && cpu.pc == kExit,
        "a guard extended over the following unit executes a patched branch delay slot");
}

void test_scratch_trampoline() {
    Fixture f;
    install_leaf(f, kMain, &generated_function);
    const std::uint32_t scratch = mhp3rd::cheats::kCheatScratchBegin;
    f.word(0u, scratch, 0x24020017u);
    f.word(0u, scratch + 4u, 0x03E00008u);
    f.word(0u, scratch + 8u, 0u);
    f.word(0u, kMain, 0x08000000u | (scratch >> 2u));
    f.word(0u, kMain + 4u, 0u);
    AllegrexContext cpu;
    cpu.gpr[31] = kExit;
    check(f.runtime.invoke_isolated_aot(kMain, cpu) && cpu.gpr[2] == 23u && cpu.pc == kExit,
        "patched jump reaches the bounded cheat trampoline and returns through normal dispatch");
    f.patches.reconcile(f.ram, kSource, kNeither);
    check(f.ram.load32(scratch) == 0u && f.ram.load32(kMain) == 0x24020003u,
        "disabling a trampoline restores both injected and replaced instructions");
}
} // namespace

int main() {
    test_owners_and_conditions();
    test_external_writes_and_source_change();
    test_bounds_and_protected_memory();
    test_overlay_identity_and_sections();
    test_execution_and_saved_original();
    test_cwcheat_integration();
    test_cwcheat_conditional_lifetime();
    test_cwcheat_write_forms();
    test_native_and_delay_slot();
    test_scratch_trampoline();
    if (failures != 0) return 1;
    std::cout << "code patch tests passed\n";
    return 0;
}
