#include "cheats/cwcheat.hpp"

#include "install/user_data.hpp"
#include "cheats/code_patches.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mhp3rd::cheats {
namespace {

constexpr std::size_t kMaxFileBytes = 1024u * 1024u;
constexpr std::uint32_t kPspRamBase = 0x08800000u;
// shortcut: type-5 copies are capped at 24 MiB; raise only with a measured per-frame budget.
constexpr std::uint32_t kMaxCopyBytes = 24u * 1024u * 1024u;
CheatFile &current_file() {
    static CheatFile file;
    return file;
}

std::filesystem::path &current_path() {
    static std::filesystem::path path;
    return path;
}

bool &current_loaded() {
    static bool loaded = false;
    return loaded;
}

bool &default_load_attempted() {
    static bool attempted = false;
    return attempted;
}

std::string trim(std::string_view text) {
    std::size_t first = 0u;
    while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) ++first;
    std::size_t last = text.size();
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1u]))) --last;
    return std::string(text.substr(first, last - first));
}

void fail(std::string *error, std::string message) {
    if (error != nullptr) *error = std::move(message);
}

std::uint64_t fnv1a64(std::string_view bytes) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const unsigned char byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::uint32_t address_of(std::uint32_t code) {
    return kPspRamBase + (code & 0x0FFFFFFFu);
}

bool reserved_range(std::uint32_t address, std::size_t bytes) {
    return !code_patches().writable(address, bytes);
}

bool parse_code_pair(const std::string &text, CodeLine &line) {
    std::istringstream input(text);
    std::string first;
    std::string second;
    std::string extra;
    if (!(input >> first >> second) || (input >> extra)) return false;
    const auto parse_word = [](std::string_view token, std::uint32_t &value) {
        // Some cheat lists repeat the hex prefix, for example 0x0X00000001.
        if (token.size() == 12u && token[0] == '0' && (token[1] == 'x' || token[1] == 'X')) token.remove_prefix(2u);
        if (token.size() != 10u || token[0] != '0' || (token[1] != 'x' && token[1] != 'X')) return false;
        const char *begin = token.data() + 2;
        const char *end = token.data() + token.size();
        const auto result = std::from_chars(begin, end, value, 16);
        return result.ec == std::errc{} && result.ptr == end;
    };
    return parse_word(first, line.first) && parse_word(second, line.second);
}

void invalidate(CheatEntry &entry, std::string message) {
    if (entry.valid) entry.error = std::move(message);
    entry.valid = false;
}

bool validate(CheatEntry &entry) {
    if (entry.lines.empty()) {
        invalidate(entry, "no code lines");
        return false;
    }
    for (std::size_t i = 0; i < entry.lines.size(); ++i) {
        const CodeLine &line = entry.lines[i];
        const std::uint32_t type = line.first >> 28u;
        const std::uint32_t address = address_of(line.first);
        if (type == 0u || type == 1u || type == 2u || type == 0xCu) {
            const unsigned size = type == 1u        ? 2u
                : type == 2u || type == 0xCu        ? 4u
                : (line.second & 0xFFFF0000u) != 0u ? 4u
                : (line.second & 0xFF00u) != 0u     ? 2u
                                                    : 1u;
            if (reserved_range(address, size)) {
                invalidate(entry, "targets MHP3-Relink-reserved guest RAM");
                return false;
            }
            continue;
        }
        if (type == 4u || type == 5u || type == 8u) {
            if (i + 1u >= entry.lines.size()) {
                invalidate(entry, "instruction is missing its data line");
                return false;
            }
            const CodeLine &data = entry.lines[i + 1u];
            const unsigned size = type == 4u ? 4u : type == 8u ? (data.first & 0xFFFF0000u) != 0u ? 2u : 1u : 1u;
            const std::uint64_t count = line.second >> 16u;
            const std::uint64_t step = static_cast<std::uint64_t>(line.second & 0xFFFFu) * size;
            const std::uint64_t repeated_length = count == 0u ? 0u : (count - 1u) * step + size;
            const std::uint64_t length = type == 5u ? line.second : repeated_length;
            if ((type != 5u && count == 0u) || length > kMaxCopyBytes) {
                invalidate(entry, "instruction range is empty or too large");
                return false;
            }
            const std::uint32_t destination = type == 5u ? address_of(data.first) : address;
            if (reserved_range(address, length) || (type == 5u && reserved_range(destination, length))) {
                invalidate(entry, "targets MHP3-Relink-reserved guest RAM");
                return false;
            }
            ++i;
            continue;
        }
        if (type == 0xDu) {
            const std::uint32_t mode = line.second >> 28u;
            if (mode <= 3u) {
                const unsigned condition = (line.second >> 20u) & 0xFu;
                if ((mode == 0u || mode == 2u) && condition > 3u) {
                    invalidate(entry, "unsupported D comparison");
                    return false;
                }
                const unsigned size = mode == 2u ? 1u : mode == 1u || mode == 3u ? 0u : 2u;
                if (size != 0u && reserved_range(address, size)) {
                    invalidate(entry, "reads MHP3-Relink-reserved guest RAM");
                    return false;
                }
                continue;
            }
            if (mode <= 7u && i + 1u < entry.lines.size() && (entry.lines[i + 1u].second & 0xFu) <= 2u) {
                if (reserved_range(address, 1u) || reserved_range(address_of(line.second), 1u)) {
                    invalidate(entry, "reads MHP3-Relink-reserved guest RAM");
                    return false;
                }
                ++i;
                continue;
            }
            invalidate(entry, "unsupported or incomplete D instruction");
            return false;
        }
        if (type == 0xEu && ((line.first >> 24u) == 0xE0u || (line.first >> 24u) == 0xE1u) &&
            (line.second >> 28u) <= 3u) {
            if (reserved_range(address_of(line.second), 1u)) {
                invalidate(entry, "reads MHP3-Relink-reserved guest RAM");
                return false;
            }
            continue;
        }
        invalidate(entry, "unsupported CWCheat instruction");
        return false;
    }
    return true;
}

bool can_access(const game::Ram &ram, std::uint32_t address, std::size_t bytes) {
    return bytes != 0u && !reserved_range(address, bytes) && ram.contains(address, bytes);
}

std::uint32_t read_value(const game::Ram &ram, std::uint32_t address, unsigned size) {
    if (size == 1u) return ram.load8(address);
    if (size == 2u) return ram.load16(address);
    return ram.load32(address);
}

void write_value(game::Ram &ram, CodePatches &patches, std::size_t owner, std::uint32_t address, unsigned size,
    std::uint32_t value) {
    if (!patches.writable(address, size)) return;
    for (unsigned byte = 0u; byte < size; ++byte)
        patches.write(ram, owner, address + byte, static_cast<std::uint8_t>(value >> (byte * 8u)));
}

bool compare(std::uint32_t left, std::uint32_t right, unsigned condition) {
    switch (condition) {
    case 0u:
        return left == right;
    case 1u:
        return left != right;
    case 2u:
        return left < right;
    case 3u:
        return left > right;
    default:
        return false;
    }
}

bool write_repeated(game::Ram &ram, CodePatches &patches, std::size_t owner, std::uint32_t base, std::uint32_t count,
    std::uint32_t step, unsigned size, std::uint32_t value, std::uint32_t add) {
    if (count == 0u) return false;
    const std::uint64_t span = static_cast<std::uint64_t>(count - 1u) * step + size;
    if (span > kMaxCopyBytes || !can_access(ram, base, static_cast<std::size_t>(span)) ||
        !patches.writable(base, static_cast<std::size_t>(span)))
        return false;
    bool wrote = false;
    for (std::uint32_t n = 0; n < count; ++n) {
        const std::uint64_t address = static_cast<std::uint64_t>(base) + static_cast<std::uint64_t>(n) * step;
        if (address > std::numeric_limits<std::uint32_t>::max()) break;
        write_value(ram, patches, owner, static_cast<std::uint32_t>(address), size, value);
        wrote = true;
        value += add;
    }
    return wrote;
}

std::filesystem::path override_for(const std::filesystem::path &source) {
    std::filesystem::path path = source;
    path.replace_extension(".enabled");
    return path;
}

bool replace_file(const std::filesystem::path &temporary, const std::filesystem::path &target) {
#if defined(_WIN32)
    return MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code ec;
    std::filesystem::rename(temporary, target, ec);
    return !ec;
#endif
}

} // namespace

bool parse(std::string_view text, CheatFile &file, std::string *error) {
    if (text.size() > kMaxFileBytes) {
        fail(error, "cheat file exceeds 1 MiB");
        return false;
    }
    CheatFile parsed;
    parsed.source_hash = fnv1a64(text);
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3u);
    CheatEntry *entry = nullptr;
    std::size_t line_number = 0u;
    while (!text.empty()) {
        ++line_number;
        const std::size_t end = text.find('\n');
        const std::string line = trim(text.substr(0u, end == std::string_view::npos ? text.size() : end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1u);
        if (line.empty() || line[0] == '#' || line.rfind("//", 0u) == 0u) continue;
        if (line.rfind("_S ", 0u) == 0u) {
            parsed.serial = trim(std::string_view(line).substr(3u));
        } else if (line.rfind("_G ", 0u) == 0u) {
            parsed.title = trim(std::string_view(line).substr(3u));
        } else if (line.rfind("_C0 ", 0u) == 0u || line.rfind("_C1 ", 0u) == 0u) {
            const bool enabled = line[2] == '1';
            parsed.entries.push_back({trim(std::string_view(line).substr(4u)), enabled, enabled, true, {}, {}});
            entry = &parsed.entries.back();
        } else if (line.rfind("_L ", 0u) == 0u) {
            if (entry == nullptr) {
                fail(error, "code line before a cheat name at line " + std::to_string(line_number));
                return false;
            }
            CodeLine code{};
            if (!parse_code_pair(trim(std::string_view(line).substr(3u)), code)) {
                invalidate(*entry, "invalid code or template placeholder at line " + std::to_string(line_number));
            } else if (entry->valid) {
                entry->lines.push_back(code);
            }
        }
    }
    if (parsed.entries.empty()) {
        fail(error, "no CWCheat entries found");
        return false;
    }
    for (CheatEntry &item : parsed.entries)
        if (item.valid) (void)validate(item);
    file = std::move(parsed);
    if (error != nullptr) error->clear();
    return true;
}

bool load_file(const std::filesystem::path &path, CheatFile &file, std::string *error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        fail(error, "cannot open cheat file");
        return false;
    }
    std::string contents;
    contents.resize(kMaxFileBytes + 1u);
    input.read(contents.data(), static_cast<std::streamsize>(contents.size()));
    const std::streamsize read = input.gcount();
    if (read < 0 || static_cast<std::size_t>(read) > kMaxFileBytes) {
        fail(error, "cheat file exceeds 1 MiB");
        return false;
    }
    contents.resize(static_cast<std::size_t>(read));
    return parse(contents, file, error);
}

bool load_enabled_overrides(const std::filesystem::path &path, CheatFile &file, std::string *error) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        if (ec) {
            fail(error, "cannot inspect cheat override file");
            return false;
        }
        if (error != nullptr) error->clear();
        return true;
    }
    std::ifstream input(path, std::ios::binary);
    std::string magic;
    std::string source;
    if (!input || !std::getline(input, magic) || !std::getline(input, source) ||
        magic != "Yakumo CWCheat overrides v1") {
        fail(error, "invalid cheat override file");
        return false;
    }
    std::ostringstream expected;
    expected << "source=" << std::hex << std::setw(16) << std::setfill('0') << file.source_hash;
    if (source != expected.str()) {
        if (error != nullptr) error->clear();
        return true;
    }
    std::string line;
    while (std::getline(input, line)) {
        const std::size_t split = line.find('=');
        if (split == std::string::npos) continue;
        std::size_t index = 0u;
        const auto result = std::from_chars(line.data(), line.data() + split, index, 10);
        if (result.ec != std::errc{} || result.ptr != line.data() + split || index >= file.entries.size()) continue;
        if (line.substr(split + 1u) == "0")
            file.entries[index].enabled = false;
        else if (line.substr(split + 1u) == "1")
            file.entries[index].enabled = true;
    }
    if (error != nullptr) error->clear();
    return true;
}

bool save_enabled_overrides(const std::filesystem::path &path, const CheatFile &file, std::string *error) {
    std::error_code ec;
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) {
        fail(error, "cannot create cheat directory");
        return false;
    }
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            fail(error, "cannot write cheat override file");
            return false;
        }
        output << "Yakumo CWCheat overrides v1\nsource=" << std::hex << std::setw(16) << std::setfill('0')
               << file.source_hash << std::dec << '\n';
        for (std::size_t i = 0; i < file.entries.size(); ++i)
            if (file.entries[i].valid) output << i << '=' << (file.entries[i].enabled ? '1' : '0') << '\n';
        output.flush();
        if (!output) {
            fail(error, "cannot finish writing cheat override file");
            return false;
        }
    }
    if (!replace_file(temporary, path)) {
        std::filesystem::remove(temporary, ec);
        fail(error, "cannot replace cheat override file");
        return false;
    }
    if (error != nullptr) error->clear();
    return true;
}

std::filesystem::path default_file_path() {
    return install::user_data_directory() / "cheats" / "NPJB40001.ini";
}

std::filesystem::path default_override_path() {
    return override_for(default_file_path());
}

void clear_executable_ranges() {
    code_patches().clear_ranges();
}

void add_executable_range(std::uint32_t address, std::size_t bytes) {
    code_patches().add_executable_range(address, bytes);
}

bool activate(const std::filesystem::path &path, std::string *error) {
    CheatFile file;
    if (!load_file(path, file, error)) return false;
    activate_parsed(path, std::move(file), error);
    return true;
}

void activate_parsed(std::filesystem::path path, CheatFile file, std::string *error) {
    const std::filesystem::path overrides = override_for(path);
    std::string override_error;
    if (!load_enabled_overrides(overrides, file, &override_error)) {
        if (error != nullptr) *error = "cheat overrides ignored: " + override_error;
    } else if (error != nullptr) {
        error->clear();
    }
    std::swap(current_file(), file);
    current_path().swap(path);
    current_loaded() = true;
    default_load_attempted() = true;
}

const std::filesystem::path &active_path() {
    return current_path();
}

CheatFile &active_file() {
    return current_file();
}

bool save_active_overrides(std::string *error) {
    if (!current_loaded()) {
        fail(error, "no cheat file is active");
        return false;
    }
    return save_enabled_overrides(override_for(current_path()), current_file(), error);
}

std::size_t execute_entry(
    const CheatEntry &entry, game::Ram &ram, std::uint32_t buttons, CodePatches *patch_state, std::size_t owner) {
    CodePatches &patches = patch_state != nullptr ? *patch_state : code_patches();
    if (!entry.enabled || !entry.valid) return 0u;
    std::size_t writes = 0u;
    for (std::size_t i = 0; i < entry.lines.size(); ++i) {
        const CodeLine &line = entry.lines[i];
        const std::uint32_t type = line.first >> 28u;
        const std::uint32_t address = address_of(line.first);
        if (type == 0u || type == 1u || type == 2u) {
            const unsigned size = type == 1u        ? 2u
                : type == 2u                        ? 4u
                : (line.second & 0xFFFF0000u) != 0u ? 4u
                : (line.second & 0xFF00u) != 0u     ? 2u
                                                    : 1u;
            if (can_access(ram, address, size)) {
                write_value(ram, patches, owner, address, size, line.second);
                ++writes;
            }
        } else if (type == 4u || type == 8u) {
            if (i + 1u >= entry.lines.size()) break;
            const CodeLine &data = entry.lines[++i];
            const std::uint32_t count = line.second >> 16u;
            const std::uint32_t units = line.second & 0xFFFFu;
            const unsigned size = type == 4u ? 4u : (data.first & 0xFFFF0000u) == 0u ? 1u : 2u;
            const std::uint32_t step = units * size;
            const std::uint32_t value = type == 4u ? data.first
                : size == 1u                       ? data.first & 0xFFu
                                                   : data.first & 0xFFFFu;
            if (write_repeated(ram, patches, owner, address, count, step, size, value, data.second)) ++writes;
        } else if (type == 5u) {
            if (i + 1u >= entry.lines.size()) break;
            const CodeLine &data = entry.lines[++i];
            const std::uint32_t length = line.second;
            const std::uint32_t destination = address_of(data.first);
            if (length <= kMaxCopyBytes && can_access(ram, address, length) && can_access(ram, destination, length) &&
                patches.writable(destination, length)) {
                std::vector<std::uint8_t> bytes(length);
                for (std::uint32_t byte = 0; byte < length; ++byte) bytes[byte] = ram.load8(address + byte);
                for (std::uint32_t byte = 0; byte < length; ++byte)
                    patches.write(ram, owner, destination + byte, bytes[byte]);
                ++writes;
            }
        } else if (type == 0xCu) {
            if (!can_access(ram, address, 4u) || ram.load32(address) != line.second) break;
        } else if (type == 0xDu) {
            const unsigned mode = line.second >> 28u;
            if (mode <= 3u) {
                const unsigned size = mode == 2u ? 1u : 2u;
                const unsigned condition = (line.second >> 20u) & 0xFu;
                if (mode == 1u || mode == 3u) {
                    const bool pressed = (buttons & (line.second & 0x0FFFFFFFu)) == (line.second & 0x0FFFFFFFu);
                    if ((mode == 1u && !pressed) || (mode == 3u && pressed)) i += (line.first & 0xFFu) + 1u;
                    continue;
                }
                const std::uint32_t expected = size == 1u ? line.second & 0xFFu : line.second & 0xFFFFu;
                const bool pass =
                    can_access(ram, address, size) && compare(read_value(ram, address, size), expected, condition);
                // D0/D2 conditional codes skip the next code line only.
                if (!pass && i + 1u < entry.lines.size()) ++i;
            } else {
                if (i + 1u >= entry.lines.size()) break;
                const CodeLine &data = entry.lines[++i];
                const unsigned size = 1u << (data.second & 0xFu);
                const std::uint32_t compare_address = address_of(line.second);
                const bool pass = can_access(ram, address, size) && can_access(ram, compare_address, size) &&
                    compare(read_value(ram, address, size), read_value(ram, compare_address, size), mode - 4u);
                if (!pass) i += data.first;
            }
        } else if (type == 0xEu) {
            const unsigned mode = line.second >> 28u;
            const unsigned size = (line.first >> 24u) == 0xE1u ? 1u : 2u;
            const unsigned skip_mask = size == 1u ? 0xFFu : 0xFFFu;
            const std::uint32_t skip = (line.first >> 16u) & skip_mask;
            const std::uint32_t expected = size == 1u ? line.first & 0xFFu : line.first & 0xFFFFu;
            const std::uint32_t compare_address = address_of(line.second);
            const bool pass = can_access(ram, compare_address, size) &&
                compare(read_value(ram, compare_address, size), expected, mode);
            if (!pass) i += skip;
        }
    }
    return writes;
}

std::size_t execute(
    const CheatFile &file, game::Ram &ram, std::uint32_t buttons, CodePatches *patch_state, bool allowed) {
    CodePatches &patches = patch_state != nullptr ? *patch_state : code_patches();
    std::vector<std::uint8_t> enabled;
    enabled.reserve(file.entries.size());
    for (const CheatEntry &entry : file.entries) enabled.push_back(allowed && entry.enabled && entry.valid);
    patches.reconcile(ram, file.source_hash, enabled);
    if (!allowed) return 0u;
    std::size_t writes = 0u;
    for (std::size_t i = 0u; i < file.entries.size(); ++i)
        writes += execute_entry(file.entries[i], ram, buttons, &patches, i);
    return writes;
}

void frame(game::Ram &ram, std::uint32_t buttons, bool allowed) {
    if (!current_loaded() && !default_load_attempted()) {
        default_load_attempted() = true;
        std::string ignored;
        (void)activate(default_file_path(), &ignored);
    }
    (void)execute(current_file(), ram, buttons, nullptr, allowed);
}

} // namespace mhp3rd::cheats
