#include "ui/cheats_screen.hpp"

#include "cheats/cwcheat.hpp"
#include "adhoc/session.hpp"
#include "install/game_identity.hpp"
#include "install/user_data.hpp"
#include "ui/file_browser.hpp"
#include "ui/layer.hpp"
#include "ui/widgets.hpp"
#if defined(MHP3RD_ANDROID_APP)
#include "platform/android_documents.hpp"
#endif

#include <imgui.h>

#include <filesystem>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <memory>
#include <system_error>
#include <string_view>
#include <utility>

namespace mhp3rd::ui {
namespace {
namespace fs = std::filesystem;

enum class Stage { Closed, List, Choose, Result };
struct State {
    Stage stage{Stage::Closed};
    std::unique_ptr<FileBrowser> browser;
    fs::path last_folder;
    std::string error;
    bool focus{};
};

State &state() {
    static State s;
    return s;
}

std::string cheat_error(const std::string &error) {
    static constexpr std::string_view kLineError = "invalid code or template placeholder at line ";
    if (error.rfind(kLineError, 0u) == 0u)
        return localize("Invalid code or template placeholder at line ") + error.substr(kLineError.size()) +
            localize(" contains an invalid CWCheat code or template placeholder.");
    static constexpr std::string_view kInstallError = "Cannot install the cheat file: ";
    if (error.rfind(kInstallError, 0u) == 0u)
        return localize("Cannot install the cheat file: ") + error.substr(kInstallError.size());
    return localize(error);
}

fs::path folder() {
    return install::user_data_directory() / "cheats";
}
fs::path file() {
    return cheats::default_file_path();
}

void go(Stage stage) {
    state().stage = stage;
    state().focus = true;
    ImGui::SetScrollY(0.0f);
}

void close() {
    State &s = state();
    s.stage = Stage::Closed;
    s.browser.reset();
    s.focus = true;
}

bool install_cheat_file(const fs::path &from, std::string &error) {
    std::error_code ec;
    const auto size = fs::file_size(from, ec);
    if (ec || size > (1u << 20)) {
        error = "The cheat file is too large or cannot be read.";
        return false;
    }
    fs::create_directories(folder(), ec);
    if (ec) {
        error = "Cannot create the cheats folder.";
        return false;
    }
    fs::path temporary = file();
    temporary += ".import";
    fs::path backup = file();
    backup += ".backup";
    fs::remove(temporary, ec);
    ec.clear();
    const bool staged = fs::copy_file(from, temporary, fs::copy_options::overwrite_existing, ec);
    if (ec || !staged) {
        error = "Cannot stage the cheat file.";
        return false;
    }
    cheats::CheatFile parsed;
    const auto staged_size = fs::file_size(temporary, ec);
    if (ec || staged_size > (1u << 20)) {
        fs::remove(temporary, ec);
        error = "The cheat file is too large or cannot be read.";
        return false;
    }
    if (!cheats::load_file(temporary, parsed, &error)) {
        fs::remove(temporary, ec);
        return false;
    }
    std::string serial;
    for (unsigned char c : parsed.serial)
        if (c != '-') serial += static_cast<char>(std::toupper(c));
    if (serial != install::kDiscId) {
        fs::remove(temporary, ec);
        error = "This cheat file is not for ULJM-05500.";
        return false;
    }
    const bool had_file = fs::exists(file(), ec) && !ec;
    if (had_file) {
        fs::remove(backup, ec);
        ec.clear();
        fs::rename(file(), backup, ec);
        if (ec) {
            fs::remove(temporary, ec);
            error = "Cannot replace the existing cheat file.";
            return false;
        }
    }
    fs::rename(temporary, file(), ec);
    if (ec) {
        const std::string failure = ec.message();
        ec.clear();
        if (had_file) fs::rename(backup, file(), ec);
        fs::remove(temporary, ec);
        error = "Cannot install the cheat file: " + failure;
        return false;
    }
    cheats::activate_parsed(file(), std::move(parsed), &error);
    if (had_file) fs::remove(backup, ec);
    return true;
}

void import_file(const fs::path &chosen) {
    State &s = state();
    std::string error;
    if (!install_cheat_file(chosen, error)) {
        s.error = error.empty() ? localize("The cheat file is not valid for this game.") : cheat_error(error);
        go(Stage::Result);
        return;
    }
    std::cout << "[cheats] imported " << install::path_to_utf8(file()) << std::endl;
    s.error.clear();
    go(Stage::Result);
}

void open_picker() {
    State &s = state();
#if defined(MHP3RD_ANDROID_APP)
    const auto picked = android::pick_cheat_to_import(install::user_data_directory() / "transfer");
    if (!picked) {
        close();
        return;
    }
    if (!picked->error.empty()) {
        s.error = cheat_error(picked->error);
        go(Stage::Result);
        return;
    }
    import_file(picked->staged);
    std::error_code ec;
    fs::remove_all(picked->staged.parent_path(), ec);
#else
    FileBrowser::Options options;
    options.extensions = {".ini"};
    options.filter_name = ".ini";
    options.listed_name = localize("CWCheat files");
    options.empty_note = localize("No .ini cheat files here.");
    fs::path start = s.last_folder;
    if (start.empty()) {
        start = FileBrowser::home() / "Downloads";
        std::error_code ec;
        if (!fs::is_directory(start, ec)) start = FileBrowser::home();
    }
    s.browser = std::make_unique<FileBrowser>(start, std::move(options));
    go(Stage::Choose);
#endif
}

bool browse(bool back) {
    State &s = state();
#if !defined(MHP3RD_ANDROID_APP)
    paragraph(
        "Choose a CWCheat .ini file. It is copied into the game's private cheats folder and applied at frame boundaries.");
    if (auto dropped = Layer::get().take_dropped_file()) {
        s.last_folder = s.browser->folder();
        s.browser.reset();
        import_file(*dropped);
        return true;
    }
    const auto result = s.browser->frame(back);
    if (result == FileBrowser::Result::Browsing) return true;
    s.last_folder = s.browser->folder();
    const fs::path chosen = s.browser->chosen();
    s.browser.reset();
    if (result == FileBrowser::Result::Cancelled) {
        close();
        return false;
    }
    import_file(chosen);
    return true;
#else
    (void)back;
    return true;
#endif
}

void list_screen(bool back) {
    if (back) {
        close();
        return;
    }
    cheats::CheatFile &f = cheats::active_file();
    section("Cheat Entries");
    if (button_row("Disable All Cheats")) {
        const auto before = f.entries;
        for (auto &entry : f.entries) entry.enabled = false;
        std::string error;
        if (!cheats::save_active_overrides(&error)) {
            f.entries = before;
            state().error = cheat_error(error);
        } else {
            state().error.clear();
        }
    }
    if (!state().error.empty()) paragraph(state().error, colors::kDanger, false);
    const bool online = adhoc_session_active();
    for (std::size_t i = 0; i < f.entries.size(); ++i) {
        auto &entry = f.entries[i];
        const std::string label = entry.name.empty() ? (localize("Entry ") + std::to_string(i + 1u)) : entry.name;
        if (!entry.valid) {
            const bool unsupported = entry.error.find("unsupported") != std::string::npos ||
                entry.error.find("reserved") != std::string::npos;
            info_row(label.c_str(), localize(unsupported ? "Unsupported: " : "Invalid: ") + cheat_error(entry.error));
            continue;
        }
        if (toggle_row((label + "##cheat" + std::to_string(i)).c_str(), entry.enabled,
                {online, online ? "Unavailable during ad hoc play" : "",
                    "Enable this cheat. Changes are saved for the next frame."})) {
            if (online) continue;
            entry.enabled = !entry.enabled;
            std::string error;
            if (!cheats::save_active_overrides(&error)) {
                entry.enabled = !entry.enabled;
                state().error = cheat_error(error);
            } else {
                state().error.clear();
            }
        }
    }
    if (button_row("Done", {false, {}, "Back to the Cheats page."})) close();
}

void result_screen(bool back) {
    if (back) {
        close();
        return;
    }
    section("Import Cheat File");
    if (state().error.empty()) {
        const auto &f = cheats::active_file();
        info_row("Game", f.title.empty() ? f.serial : f.title);
        info_row("Entries", std::to_string(f.entries.size()));
        paragraph(
            "The file was imported. Entries marked enabled are applied every frame; open the list to change them.");
    } else
        paragraph(localize("Not imported: ") + state().error, colors::kDanger, false);
    if (button_row("Open Cheat List", {false, {}, "Enable or disable individual entries."})) go(Stage::List);
    if (button_row("Done", {false, {}, "Back to the Cheats page."})) close();
}
} // namespace

void cheats_rows() {
    State &s = state();
    if (s.focus) {
        focus_next_row();
        s.focus = false;
    }
    if (cheats::active_path().empty()) {
        std::error_code ec;
        if (fs::is_regular_file(cheats::default_file_path(), ec)) {
            std::string ignored;
            (void)cheats::activate(cheats::default_file_path(), &ignored);
        }
    }
    const auto &f = cheats::active_file();
    const std::size_t valid = static_cast<std::size_t>(
        std::count_if(f.entries.begin(), f.entries.end(), [](const auto &e) { return e.valid; }));
    if (button_row("Import Cheat File…", {false, {}, "Import a CWCheat .ini file for ULJM-05500."})) open_picker();
    if (!f.entries.empty()) {
        info_row("Cheat File", f.title.empty() ? f.serial : f.title);
        info_row("Valid Entries", std::to_string(valid) + " / " + std::to_string(f.entries.size()));
        if (button_row("Open Cheat List…", {false, {}, "Enable or disable individual cheats."})) go(Stage::List);
    } else {
        paragraph("No cheat file is installed. Import the supplied ULJM05500.ini file to use it.", colors::kTextDim);
    }
}

bool cheats_screen_open() {
    return state().stage != Stage::Closed;
}
bool cheats_screen(bool back) {
    switch (state().stage) {
    case Stage::Closed:
        return false;
    case Stage::List:
        list_screen(back);
        break;
    case Stage::Choose:
        return browse(back);
    case Stage::Result:
        result_screen(back);
        break;
    }
    return true;
}

std::string cheats_screen_path() {
    static constexpr const char *names[] = {"", "List", "Import", "Result"};
    return names[static_cast<unsigned>(state().stage)];
}
} // namespace mhp3rd::ui
