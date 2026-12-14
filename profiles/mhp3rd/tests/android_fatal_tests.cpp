// Actual Android fatal-log logic with synthetic OS, dialog and picker boundaries.
#include "platform/android_fatal.hpp"
#include "platform/android_documents.hpp"
#include <SDL3/SDL.h>
#include <sys/system_properties.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <regex>
#include <stdexcept>

#if defined(MHP3RD_TEST_GCOV)
extern "C" void __gcov_dump();
#elif defined(MHP3RD_TEST_LLVM_COVERAGE)
extern "C" int __llvm_profile_write_file();
#endif

namespace {
namespace fs = std::filesystem;
std::map<std::string, std::string> properties;
std::string scenario;
std::string storage;
fs::path expected_staging;
bool cancelled{};
std::string copy_error;
unsigned dialogs{}, picks{};

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}
std::string read(const fs::path &path) {
    std::ifstream stream(path, std::ios::binary);
    require(bool(stream), "fixture file exists");
    return {std::istreambuf_iterator<char>(stream), {}};
}
void write(const fs::path &path, const std::string &text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}
void flush_profile() {
    // _Exit intentionally skips runtime destructors; persist executed counters.
#if defined(MHP3RD_TEST_GCOV)
    __gcov_dump();
#elif defined(MHP3RD_TEST_LLVM_COVERAGE)
    require(__llvm_profile_write_file() == 0, "write LLVM fatal-process profile");
#endif
}

void summary_contracts() {
    using mhp3rd::android::system_summary;
    require(system_summary() == "Android  (API 35)", "missing properties remain safe");
    properties = {{"ro.build.version.release", "15"}, {"ro.product.manufacturer", "Fixture"},
        {"ro.product.model", "Phone"}, {"ro.soc.model", "Chip"}, {"ro.board.platform", "Fallback"}};
    require(system_summary() == "Android 15 (API 35), Fixture Phone (Chip)",
        "release, device and SoC are reported without board duplication");
    properties.erase("ro.soc.model");
    properties.erase("ro.product.manufacturer");
    require(system_summary() == "Android 15 (API 35), Phone (Fallback)",
        "model-only identity and board fallback retain spacing");
    properties.erase("ro.product.model");
    properties.erase("ro.board.platform");
    properties["ro.product.manufacturer"] = "Fixture";
    require(system_summary() == "Android 15 (API 35), Fixture ",
        "manufacturer-only identity follows the current formatting contract");
}

void log_contracts(const fs::path &root) {
    using mhp3rd::android::save_logs;
    const auto logs = root / "storage";
    write(logs / "yakumo.log", "current public log\r\n");
    write(logs / "yakumo-previous.log", "previous public log");
    write(logs / "yakumo-fatal.log", "fatal public log");
    write(logs / "logs/nested/detail.txt", "nested public log");
    write(logs / "unrelated.txt", "private unrelated data");
    expected_staging = logs / "transfer/export";
    for (const char *mode : {"success", "cancel", "error"}) {
        cancelled = std::string(mode) == "cancel";
        copy_error = std::string(mode) == "error" ? "provider denied" : "";
        write(logs / "transfer/stale.txt", "discard stale staging");
        const auto result = save_logs(logs, "export");
        require(bool(result) == !cancelled, "picker cancellation returns no saved result");
        if (result) {
            require(result->where == "picked fixture/export", "result appends the staged folder name");
            require(result->error == copy_error, "provider error remains visible");
        }
        require(!fs::exists(logs / "transfer"), "success, cancellation and error remove temporary staging");
        require(read(logs / "yakumo.log") == "current public log\r\n" &&
                read(logs / "unrelated.txt") == "private unrelated data",
            "export preserves source log bytes and unrelated files");
    }
    expected_staging.clear();
    cancelled = true;
    const auto empty = root / "empty";
    fs::create_directory(empty);
    require(!save_logs(empty, "export") && !fs::exists(empty / "transfer"),
        "missing logs and a cancelled picker leave no temporary files");
}
} // namespace

int __system_property_get(const char *name, char *value) {
    const auto found = properties.find(name);
    if (found == properties.end()) return 0;
    require(found->second.size() < PROP_VALUE_MAX, "fixture property fits the Android ABI budget");
    std::memcpy(value, found->second.c_str(), found->second.size() + 1);
    return static_cast<int>(found->second.size());
}
int SDL_GetAndroidSDKVersion() {
    return 35;
}
const char *SDL_GetAndroidInternalStoragePath() {
    return scenario == "no-storage" ? nullptr : storage.c_str();
}
bool SDL_ShowMessageBox(const SDL_MessageBoxData *data, int *pressed) {
    require(++dialogs <= 3, "fatal dialog retry count is bounded");
    require(data && pressed && data->flags == SDL_MESSAGEBOX_ERROR && !data->window && !data->colorScheme,
        "fatal dialog has error flags and safe default ownership");
    require(std::string(data->title) == "Fixture fatal", "fatal title reaches the dialog");
    require(data->numbuttons == (storage.empty() ? 1 : 2), "save is available only with internal storage");
    require(data->buttons[0].buttonID == 2 && data->buttons[0].flags == SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT &&
            std::string(data->buttons[0].text) == "Close",
        "Escape closes the application");
    if (!storage.empty())
        require(data->buttons[1].buttonID == 1 && data->buttons[1].flags == SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT &&
                std::string(data->buttons[1].text) == "Save the log…",
            "Enter offers log export");
    std::cout << "DIALOG " << dialogs << " buttons=" << data->numbuttons << '\n' << data->message << '\n';
    const bool save = (scenario == "save" || scenario == "cancel" || scenario == "copy-error" || scenario == "retry") &&
        dialogs <= (scenario == "retry" ? 2u : 1u);
    if (!save) flush_profile();
    *pressed = save ? 1 : 2;
    return scenario != "dialog-fails";
}
namespace mhp3rd::android {
std::optional<PickedExport> pick_folder_and_copy(const fs::path &local) {
    ++picks;
    require(fs::is_directory(local), "export prepares the selected log folder");
    if (!expected_staging.empty()) {
        require(local == expected_staging, "picker receives the requested local export folder");
        require(!fs::exists(local.parent_path() / "stale.txt"), "old staging is removed before export");
        require(read(local / "yakumo.log") == "current public log\r\n" &&
                read(local / "yakumo-previous.log") == "previous public log" &&
                read(local / "yakumo-fatal.log") == "fatal public log" &&
                read(local / "logs/nested/detail.txt") == "nested public log",
            "current, previous, fatal and nested logs preserve exact bytes");
        require(!fs::exists(local / "unrelated.txt"), "unrelated private files are not exported");
    } else if (!scenario.empty()) {
        require(std::regex_match(local.filename().string(),
                    std::regex("MHP3-Relink log [0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}-[0-9]{2}-[0-9]{2}")),
            "fatal export uses the branded timestamp folder");
        require(read(local / "yakumo-fatal.log") == "current fatal-process log\n",
            "fatal export preserves a copy of the current log");
        std::cout << "PICK " << local.filename().string() << '\n';
    }
    if (cancelled || scenario == "cancel" || (scenario == "retry" && picks == 1)) return std::nullopt;
    return PickedExport{"picked fixture", scenario == "copy-error" ? "provider denied" : copy_error};
}
} // namespace mhp3rd::android

int main(int argc, char **argv) {
    try {
        if (argc == 3) {
            scenario = argv[1];
            storage = scenario == "no-storage" || scenario == "empty-storage" ? "" : argv[2];
            mhp3rd::android::fatal_error("Fixture fatal", "Synthetic fatal explanation", 37);
        }
        require(argc == 1, "only isolated fatal subprocesses take arguments");
        summary_contracts();
        const auto root = fs::temp_directory_path() /
            ("yakumo-fatal-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directory(root);
        log_contracts(root);
        fs::remove_all(root);
        std::cout << "Android fatal-log host contracts passed\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
