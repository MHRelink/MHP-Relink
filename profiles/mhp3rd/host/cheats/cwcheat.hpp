#pragma once

#include "game/guest_ram.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace mhp3rd::cheats {

class CodePatches;

struct CodeLine {
    std::uint32_t first{};
    std::uint32_t second{};
};

struct CheatEntry {
    std::string name;
    bool enabled_by_default{};
    bool enabled{};
    bool valid{true};
    std::string error;
    std::vector<CodeLine> lines;
};

struct CheatFile {
    std::string serial;
    std::string title;
    std::uint64_t source_hash{};
    std::vector<CheatEntry> entries;
};

[[nodiscard]] bool parse(std::string_view text, CheatFile &file, std::string *error = nullptr);
[[nodiscard]] bool load_file(const std::filesystem::path &path, CheatFile &file, std::string *error = nullptr);
[[nodiscard]] bool load_enabled_overrides(
    const std::filesystem::path &path, CheatFile &file, std::string *error = nullptr);
[[nodiscard]] bool save_enabled_overrides(
    const std::filesystem::path &path, const CheatFile &file, std::string *error = nullptr);

[[nodiscard]] std::filesystem::path default_file_path();
[[nodiscard]] std::filesystem::path default_override_path();
void clear_executable_ranges();
void add_executable_range(std::uint32_t address, std::size_t bytes);
[[nodiscard]] bool activate(const std::filesystem::path &path, std::string *error = nullptr);
// Commit a parsed snapshot without reopening a file that was just imported.
void activate_parsed(std::filesystem::path path, CheatFile file, std::string *error = nullptr);
[[nodiscard]] const std::filesystem::path &active_path();
[[nodiscard]] CheatFile &active_file();
[[nodiscard]] bool save_active_overrides(std::string *error = nullptr);

[[nodiscard]] std::size_t execute_entry(const CheatEntry &entry, game::Ram &ram, std::uint32_t buttons = 0u,
    CodePatches *patches = nullptr, std::size_t owner = 0u);
[[nodiscard]] std::size_t execute(const CheatFile &file, game::Ram &ram, std::uint32_t buttons = 0u,
    CodePatches *patches = nullptr, bool allowed = true);
void frame(game::Ram &ram, std::uint32_t buttons = 0u, bool allowed = true);

} // namespace mhp3rd::cheats
