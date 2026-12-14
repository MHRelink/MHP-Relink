#include "platform/android_performance.hpp"

#include <dlfcn.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
std::string scenario;
unsigned opens{}, lookups{}, reports{};
std::int64_t reported_ns{};

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

void set_hint_disabled(bool disabled) {
#ifdef _WIN32
    _putenv_s("MHP3RD_NO_PERFORMANCE_HINT", disabled ? "1" : "");
#else
    if (disabled) setenv("MHP3RD_NO_PERFORMANCE_HINT", "1", 1);
    else unsetenv("MHP3RD_NO_PERFORMANCE_HINT");
#endif
}

void *manager() {
    return reinterpret_cast<void *>(0x1234);
}

void *session(void *owner, const std::int32_t *threads, std::size_t count, std::int64_t target) {
    require(owner == reinterpret_cast<void *>(0x1234), "manager is passed to session creation");
    require(threads != nullptr && count == 1u && threads[0] > 0, "the game thread is passed to session creation");
    require(target == 25'000'000, "performance target matches one frame budget");
    return scenario == "session_failure" ? nullptr : reinterpret_cast<void *>(0x5678);
}

int report(void *state, std::int64_t work_ns) {
    require(state == reinterpret_cast<void *>(0x5678), "session is passed to the report call");
    ++reports;
    reported_ns = work_ns;
    return 0;
}

} // namespace

extern "C" void *yakumo_test_dlopen(const char *name, int flags) noexcept(noexcept(dlopen(nullptr, 0))) {
    require(std::strcmp(name, "libandroid.so") == 0, "performance hints load libandroid.so");
    require(flags == (RTLD_NOW | RTLD_LOCAL), "performance hints keep library symbols local");
    ++opens;
    return scenario == "missing_library" ? nullptr : reinterpret_cast<void *>(1);
}

extern "C" void *yakumo_test_dlsym(void *library, const char *name) noexcept(noexcept(dlsym(nullptr, nullptr))) {
    require(library == reinterpret_cast<void *>(1), "performance symbols use the opened library");
    ++lookups;
    if (scenario == "missing_symbols") return nullptr;
    if (std::strcmp(name, "APerformanceHint_getManager") == 0) return reinterpret_cast<void *>(manager);
    if (std::strcmp(name, "APerformanceHint_createSession") == 0) return reinterpret_cast<void *>(session);
    if (std::strcmp(name, "APerformanceHint_reportActualWorkDuration") == 0) return reinterpret_cast<void *>(report);
    throw std::runtime_error("unexpected performance symbol");
}

extern "C" int yakumo_test_gettid() noexcept {
    return 42;
}

int main(int argc, char **argv) {
    try {
        require(argc == 2, "one isolated performance scenario is required");
        scenario = argv[1];
        set_hint_disabled(scenario == "disabled");
        mhp3rd::android::report_frame_work(0);
        mhp3rd::android::report_frame_work(-1);
        mhp3rd::android::report_frame_work(12'345'678);
        const bool loaded = scenario != "disabled" && scenario != "missing_library" && scenario != "missing_symbols";
        const bool created = loaded && scenario != "session_failure";
        require(opens == (scenario == "disabled" ? 0u : 1u), "performance hints initialize once");
        require(lookups == (loaded ? 3u : scenario == "missing_library" || scenario == "disabled" ? 0u : 3u),
            "performance symbols are resolved as one group");
        require(reports == (created ? 1u : 0u) && (reports == 0u || reported_ns == 12'345'678),
            "only positive frame work reaches Android");
        std::cout << "Android performance contracts passed: " << scenario << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}