#include "cheats/cwcheat.hpp"

#include <iostream>
#include <filesystem>
#include <string>
#include <chrono>
#include <fstream>
#include <utility>

namespace mhp3rd::install {
std::filesystem::path user_data_directory() {
    return {};
}
}

namespace {
int failures{};
void check(bool condition, const char *message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

void test_parse_and_defaults() {
    mhp3rd::cheats::CheatFile file;
    std::string error;
    check(mhp3rd::cheats::parse(
              "_S NPJB40001\n_G test\n_C0 off\n_L 0x00E4AD18 0x00000064\n_C1 on\n_L 0x10E4A496 0x00000363\n", file,
              &error),
        "parses CWCheat entries");
    check(file.serial == "NPJB40001" && file.entries.size() == 2u, "keeps header and entry count");
    check(!file.entries[0].enabled && file.entries[1].enabled, "keeps C0/C1 defaults");
}

void test_duplicate_hex_prefix() {
    using namespace mhp3rd::cheats;
    CheatFile file;
    check(parse("_C1 repeated prefixes\n_L 0x0X20004000 0x0X00000023\n"
                "_L 0x00004004 0X0x0000005A\n_C1 reserved\n_L 0x0X20001000 0x0X00000001\n",
              file) &&
            file.entries.size() == 2u,
        "imports entries with doubled hex prefixes");
    if (file.entries.size() != 2u) return;
    mhp3rd::game::BufferRam ram(0x08804000u, 0x100u);
    check(execute_entry(file.entries[0], ram) == 2u && ram.load32(0x08804000u) == 0x23u &&
            ram.load8(0x08804004u) == 0x5Au,
        "doubled hex prefixes use the same addresses and values as ordinary words");
    check(!file.entries[1].valid && file.entries[1].error.find("reserved") != std::string::npos,
        "normalizing a hex prefix does not allow writes to reserved guest memory");
}

void test_placeholders_are_invalid() {
    mhp3rd::cheats::CheatFile file;
    check(mhp3rd::cheats::parse("_C0 template\n_L 0x20004000 0x0X0000NNNN\n", file), "imports template entry");
    check(!file.entries[0].valid && file.entries[0].error.find("placeholder") != std::string::npos,
        "rejects placeholder code");
}

void test_parse_boundaries() {
    using namespace mhp3rd::cheats;
    CheatFile file;
    std::string error;
    check(!parse("_L 0x00004000 0x00000001\n", file, &error) && error.find("before") != std::string::npos,
        "rejects code before an entry name");
    check(!parse("# comment\n// comment\n_G header only\n", file, &error) && !error.empty(),
        "rejects files without entries");
    check(!parse(std::string(1024u * 1024u + 1u, ' '), file, &error), "rejects oversized source text");
    check(parse("\xEF\xBB\xBF  _C1 trimmed \r\n_L 0X00004000 0X00000001", file, &error) &&
            file.entries[0].name == "trimmed" && file.entries[0].valid && error.empty(),
        "accepts BOM, CRLF, uppercase hex prefix and a final line without newline");
    for (const char *codes : {"", "_L 0x00004000 0x00000001 extra\n", "_L 0x00004000\n", "_L 0x40004000 0x00010001\n",
             "_L 0x40004000 0x00000001\n_L 0x00000001 0x00000000\n",
             "_L 0x50004000 0x01800001\n_L 0x00004010 0x00000000\n",
             "_L 0x50004000 0x00000001\n_L 0x00000010 0x00000000\n", "_L 0xD0004000 0x00400000\n",
             "_L 0xD0000010 0x00000000\n", "_L 0xD0004000 0x40004004\n",
             "_L 0xD0004000 0x40004004\n_L 0x00000001 0x00000003\n",
             "_L 0xD0000010 0x40004004\n_L 0x00000001 0x00000000\n", "_L 0xE0010001 0x00000010\n",
             "_L 0x60004000 0x00000001\n", "_L 0x0X0x20004000 0x00000001\n"}) {
        check(parse(std::string("_C1 invalid\n") + codes, file, &error) && !file.entries[0].valid &&
                !file.entries[0].error.empty(),
            "invalid entries retain an explanation without rejecting the whole file");
    }
}

void test_writes_and_bounds() {
    mhp3rd::cheats::clear_executable_ranges();
    mhp3rd::game::BufferRam ram(0x08804000u, 0x100u);
    mhp3rd::cheats::CheatFile file;
    check(mhp3rd::cheats::parse("_C1 writes\n_L 0x00004000 0x11223344\n", file), "parses write");
    check(mhp3rd::cheats::execute(file, ram) == 1u && ram.load8(0x08804000u) == 0x44u &&
            ram.load32(0x08804000u) == 0x11223344u,
        "writes with normalized address");
    mhp3rd::cheats::CheatFile reserved;
    check(mhp3rd::cheats::parse("_C1 reserved\n_L 0x00000010 0x00000001\n", reserved), "parses reserved entry");
    check(!reserved.entries[0].valid, "rejects Yakumo reserved range");
}

void test_repeat_and_condition() {
    mhp3rd::game::BufferRam ram(0x08804000u, 0x100u);
    mhp3rd::cheats::CheatFile file;
    check(mhp3rd::cheats::parse("_C1 repeat\n_L 0x80004000 0x00030002\n_L 0x00000007 0x00000002\n", file),
        "parses repeated write");
    check(mhp3rd::cheats::execute(file, ram) == 1u && ram.load8(0x08804000u) == 7u && ram.load8(0x08804002u) == 9u &&
            ram.load8(0x08804004u) == 11u,
        "executes repeated write");

    mhp3rd::game::BufferRam short_ram(0x08804000u, 4u);
    check(mhp3rd::cheats::execute(file, short_ram) == 0u && short_ram.load32(0x08804000u) == 0u,
        "rejects a repeated write whose full span is outside RAM");
}

void test_conditional_skip() {
    mhp3rd::game::BufferRam ram(0x08804000u, 0x100u);
    mhp3rd::cheats::CheatFile file;
    check(mhp3rd::cheats::parse(
              "_C1 condition\n_L 0xD0004000 0x00000001\n_L 0x20004004 0x00000011\n_L 0x20004008 0x00000022\n", file),
        "parses D conditional code");
    mhp3rd::cheats::execute(file, ram);
    check(ram.load32(0x08804004u) == 0u && ram.load32(0x08804008u) == 0x22u,
        "D0 skips one instruction when its comparison fails");

    mhp3rd::game::BufferRam multiline_ram(0x08804000u, 0x100u);
    mhp3rd::cheats::CheatFile multiline;
    check(mhp3rd::cheats::parse("_C1 parameter-line skip\n_L 0xD0004000 0x00000001\n"
                                "_L 0x40004010 0x00010001\n_L 0x40004020 0x00000000\n",
              multiline),
        "parses a conditional that lands on a repeat instruction's data line");
    check(mhp3rd::cheats::execute(multiline, multiline_ram) == 0u && multiline_ram.load32(0x08804010u) == 0u &&
            multiline_ram.load32(0x08804020u) == 0u,
        "a skipped multiline parameter cannot read beyond the entry");
}

void test_button_skip_and_executable_parse() {
    using namespace mhp3rd::cheats;
    clear_executable_ranges();
    add_executable_range(0x08804010u, 0x20u);
    CheatFile code_patch;
    check(parse("_C1 patch\n_L 0x20004010 0x00000001\n", code_patch), "parses AOT patch entry");
    check(code_patch.entries[0].valid, "accepts an executable patch for runtime interpretation");
    clear_executable_ranges();

    mhp3rd::game::BufferRam ram(0x08804000u, 0x100u);
    CheatFile file;
    check(
        parse(
            "_C1 button\n_L 0xD0000001 0x10000001\n_L 0x20004004 0x00000011\n_L 0x20004008 0x00000022\n_L 0x2000400C 0x00000033\n",
            file),
        "parses D1 button condition");
    execute(file, ram, 0u);
    check(ram.load32(0x08804004u) == 0u && ram.load32(0x08804008u) == 0u && ram.load32(0x0880400Cu) == 0x33u,
        "D1 skips the encoded lines plus one when the button is up");

    mhp3rd::game::BufferRam pressed_ram(0x08804000u, 0x100u);
    execute(file, pressed_ram, 1u);
    check(pressed_ram.load32(0x08804004u) == 0x11u && pressed_ram.load32(0x08804008u) == 0x22u &&
            pressed_ram.load32(0x0880400Cu) == 0x33u,
        "D1 runs every following line when the button is down");

    mhp3rd::cheats::CheatFile release;
    check(
        parse(
            "_C1 release\n_L 0xD0000001 0x30000001\n_L 0x20004004 0x00000011\n_L 0x20004008 0x00000022\n_L 0x2000400C 0x00000033\n",
            release),
        "parses D3 button condition");
    mhp3rd::game::BufferRam released_ram(0x08804000u, 0x100u);
    execute(release, released_ram, 1u);
    check(released_ram.load32(0x08804004u) == 0u && released_ram.load32(0x08804008u) == 0u &&
            released_ram.load32(0x0880400Cu) == 0x33u,
        "D3 skips the next two raw lines while its button is down");

    mhp3rd::game::BufferRam unreleased_ram(0x08804000u, 0x100u);
    execute(release, unreleased_ram, 0u);
    check(unreleased_ram.load32(0x08804004u) == 0x11u && unreleased_ram.load32(0x08804008u) == 0x22u &&
            unreleased_ram.load32(0x0880400Cu) == 0x33u,
        "D3 executes the following lines while its button is up");
}

void test_override_sidecar() {
    using namespace mhp3rd::cheats;
    CheatFile file;
    check(parse("_C0 off\n_L 0x00004000 0x00000001\n", file), "parses sidecar source");
    const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("yakumo-cheat-" + std::to_string(id) + ".enabled");
    file.entries[0].enabled = true;
    std::string error;
    check(save_enabled_overrides(path, file, &error), "writes enabled-state sidecar");
    CheatFile reloaded;
    check(parse("_C0 off\n_L 0x00004000 0x00000001\n", reloaded) && load_enabled_overrides(path, reloaded, &error) &&
            reloaded.entries[0].enabled,
        "restores a matching entry override");
    CheatFile changed;
    check(parse("_C0 changed\n_L 0x00004000 0x00000002\n", changed) && load_enabled_overrides(path, changed, &error) &&
            !changed.entries[0].enabled,
        "ignores overrides for changed source text");
    std::error_code ec;
    std::filesystem::remove(path, ec);
}

void test_copy_and_comparisons() {
    using namespace mhp3rd::cheats;
    clear_executable_ranges();
    mhp3rd::game::BufferRam ram(0x08804000u, 0x100u);
    ram.store32(0x08804000u, 0x44332211u);
    CheatFile file;
    check(parse("_C1 overlap copy\n_L 0x50004000 0x00000004\n_L 0x00004001 0x00000000\n", file) &&
            execute(file, ram) == 1u && ram.load32(0x08804001u) == 0x44332211u,
        "overlapping copies read the complete source before writing");
    mhp3rd::game::BufferRam short_ram(0x08804000u, 4u);
    check(execute(file, short_ram) == 0u && short_ram.load32(0x08804000u) == 0u,
        "copy rejects a destination that crosses the RAM boundary");
    check(parse("_C1 halfwords\n_L 0x80004010 0x00020002\n_L 0x10001234 0x00000001\n", file) &&
            execute(file, ram) == 1u && ram.load16(0x08804010u) == 0x1234u && ram.load16(0x08804014u) == 0x1235u,
        "type 8 halfword repeats scale the stride and increment values");
    check(parse("_C1 stopper\n_L 0xC0004000 0x00000007\n_L 0x20004020 0x00000055\n", file),
        "parses stop-on-mismatch condition");
    check(execute(file, ram) == 0u && ram.load32(0x08804020u) == 0u, "C mismatch stops remaining writes");
    ram.store32(0x08804000u, 7u);
    check(execute(file, ram) == 1u && ram.load32(0x08804020u) == 0x55u, "C match permits remaining writes");
    const struct {
        const char *code;
        bool zero_matches;
    } conditions[] = {
        {"_L 0xD0004000 0x20000007\n", false},
        {"_L 0xD0004000 0x20100008\n", true},
        {"_L 0xD0004000 0x20200008\n", true},
        {"_L 0xD0004000 0x20300006\n", false},
        {"_L 0xD0004000 0x40004004\n_L 0x00000001 0x00000002\n", false},
        {"_L 0xE1010007 0x00004000\n", false},
        {"_L 0xE0010007 0x00004000\n", false},
    };
    for (const auto &[condition, zero_matches] : conditions) {
        ram.store32(0x08804004u, 7u);
        ram.store32(0x08804020u, 0u);
        check(parse(std::string("_C1 conditional\n") + condition + "_L 0x20004020 0x00000055\n", file) &&
                file.entries[0].valid && execute(file, ram) == 1u && ram.load32(0x08804020u) == 0x55u,
            "D byte comparisons, D address comparisons and E byte/halfword matches permit writes");
        ram.store32(0x08804000u, 0u);
        ram.store32(0x08804020u, 0u);
        check(execute(file, ram) == (zero_matches ? 1u : 0u) && ram.load32(0x08804020u) == (zero_matches ? 0x55u : 0u),
            "comparisons against zero preserve equality, inequality and ordering semantics");
        ram.store32(0x08804000u, 7u);
    }
}

void test_file_activation_and_errors() {
    using namespace mhp3rd::cheats;
    std::string error;
    check(!save_active_overrides(&error) && !error.empty(), "cannot save before a file is active");
    check(
        default_file_path().filename() == "NPJB40001.ini" && default_override_path().filename() == "NPJB40001.enabled",
        "default sidecar shares the cheat filename");
    const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path() / ("yakumo-cheat-files-" + std::to_string(id));
    std::filesystem::create_directories(root);
    const auto path = root / "fixture.ini";
    const auto sidecar = root / "fixture.enabled";
    CheatFile file;
    check(!load_file(path, file, &error) && !error.empty(), "reports missing cheat source");
    check(load_enabled_overrides(sidecar, file, &error) && error.empty(), "missing sidecar keeps defaults");
    {
        std::ofstream output(path, std::ios::binary);
        output << std::string(1024u * 1024u + 1u, ' ');
    }
    check(!load_file(path, file, &error), "rejects oversized files before parsing");
    {
        std::ofstream output(path);
        output << "_C1 first\n_L 0x00004000 0x00000011\n_C0 second\n_L 0x00004001 0x00000022\n";
    }
    check(load_file(path, file, &error) && save_enabled_overrides(sidecar, file, &error),
        "loads a source and saves its override identity");
    {
        std::ofstream output(sidecar, std::ios::app | std::ios::binary);
        output << "0=0\nignored\nx=1\n99=1\n0=2\n1=1\n";
    }
    check(load_enabled_overrides(sidecar, file, &error) && !file.entries[0].enabled && file.entries[1].enabled,
        "sidecars accept valid overrides and ignore malformed, out-of-range and unknown values");
    check(activate(path, &error) && error.empty() && active_path() == path && active_file().entries[1].enabled,
        "activation applies sidecar state and remembers its source");
    check(!activate(root / "missing.ini", &error) && active_path() == path,
        "a missing replacement source preserves the active file");
    check(save_active_overrides(&error), "saves the active file's toggles");
    {
        std::ofstream output(sidecar);
        output << "wrong header\nsource=invalid\n";
    }
    check(activate(path, &error) && error.find("ignored") != std::string::npos && active_file().entries[0].enabled,
        "a corrupt sidecar warns while loading source defaults");
    mhp3rd::game::BufferRam ram(0x08804000u, 4u);
    frame(ram);
    check(
        ram.load8(0x08804000u) == 0x11u && ram.load8(0x08804001u) == 0u, "frame executes only enabled active entries");
    CheatFile validated;
    check(load_file(path, validated, &error), "loads a snapshot before committing an imported file");
    const auto validated_hash = validated.source_hash;
    {
        std::ofstream output(path, std::ios::trunc);
        output << "_S ULJM00000\n_C1 Changed source\n_L 0x00004000 0x00000099\n";
    }
    activate_parsed(path, validated, &error);
    ram.store8(0x08804000u, 0u);
    frame(ram);
    check(active_path() == path && active_file().source_hash == validated_hash &&
            active_file().entries[0].name == "first" && ram.load8(0x08804000u) == 0x11u,
        "committing a validated snapshot never rereads replacement bytes from its path");
    std::filesystem::remove(path);
    activate_parsed(path, std::move(validated), &error);
    check(active_path() == path && active_file().source_hash == validated_hash && active_file().entries[0].enabled,
        "a validated commit requires no second open after installation");
    check(!activate(path, &error) && active_path() == path && active_file().source_hash == validated_hash &&
            active_file().entries[0].enabled,
        "a failed later activation preserves the complete committed snapshot");
    const auto blocked = root / "blocked";
    std::ofstream(blocked).put('x');
    check(!save_enabled_overrides(blocked / "state.enabled", file, &error), "reports a parent path blocked by a file");
    const auto target = root / "directory.enabled";
    std::filesystem::create_directory(target);
    check(!save_enabled_overrides(target, file, &error) && !std::filesystem::exists(root / "directory.enabled.tmp"),
        "failed replacement cleans up its temporary file");
    std::filesystem::create_directory(root / "unwritable.enabled.tmp");
    check(!save_enabled_overrides(root / "unwritable.enabled", file, &error),
        "reports an override temporary path blocked by a directory");
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}
} // namespace

int main() {
    test_parse_and_defaults();
    test_duplicate_hex_prefix();
    test_placeholders_are_invalid();
    test_parse_boundaries();
    test_writes_and_bounds();
    test_repeat_and_condition();
    test_conditional_skip();
    test_button_skip_and_executable_parse();
    test_override_sidecar();
    test_copy_and_comparisons();
    test_file_activation_and_errors();
    if (failures != 0) return 1;
    std::cout << "cwcheat tests passed\n";
    return 0;
}
