#include "app_paths.hpp"
#include "SDL3/SDL.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

int yakumo_android_app_main(int argc, char **argv);

namespace {

std::string scenario;
std::string storage;
constexpr char kFont[] = "font fixture bytes";

[[noreturn]] void fail(const char *message) {
    std::fprintf(stderr, "%s\n", message);
    std::abort();
}

void require(bool condition, const char *message) {
    if (!condition) fail(message);
}

} // namespace

const char *yakumo_test_get_storage() {
    return scenario == "no_storage" ? nullptr : storage.c_str();
}

void yakumo_test_set_hint(const char *name, const char *value) {
    require(std::strcmp(name, "SDL_ANDROID_TRAP_BACK_BUTTON") == 0, "unexpected SDL hint");
    require(std::strcmp(value, "1") == 0, "unexpected SDL hint value");
}

SDL_IOStream *yakumo_test_io_from_file(const char *path, const char *mode) {
    require(std::strcmp(path, "fonts/NotoSansCJKjp-Regular.otf") == 0, "unexpected Android asset");
    require(std::strcmp(mode, "rb") == 0, "unexpected Android asset mode");
    if (scenario == "no_asset") return nullptr;
    return new SDL_IOStream{{kFont, kFont + sizeof(kFont) - 1}};
}

Sint64 yakumo_test_get_io_size(SDL_IOStream *stream) {
    require(stream != nullptr, "size query needs a stream");
    return static_cast<Sint64>(stream->data.size());
}

void *yakumo_test_load_file_io(SDL_IOStream *stream, std::size_t *size, bool close_stream) {
    require(stream != nullptr && size != nullptr, "load needs a stream and size");
    if (scenario == "load_error") {
        if (close_stream) delete stream;
        return nullptr;
    }
    void *data = std::malloc(stream->data.size());
    require(data != nullptr, "fixture allocation failed");
    std::memcpy(data, stream->data.data(), stream->data.size());
    *size = stream->data.size();
    if (close_stream) delete stream;
    return data;
}

void yakumo_test_close_io(SDL_IOStream *stream) {
    delete stream;
}

void yakumo_test_free(void *data) {
    std::free(data);
}

extern "C" int yakumo_test_pthread_create(pthread_t *thread, const pthread_attr_t *attributes,
    void *(*start)(void *), void *argument) {
    std::size_t stack_size{};
    require(pthread_attr_getstacksize(attributes, &stack_size) == 0, "game thread stack is queryable");
    require(stack_size == 64u * 1024u * 1024u, "game thread gets the configured 64 MiB stack");
    if (scenario == "thread_failure") return EAGAIN;
    return pthread_create(thread, attributes, start, argument);
}

int yakumo_main(int argc, char **argv) {
    require(argc == 1 && argv != nullptr, "game entry receives the original argument vector");
    return scenario == "game_failure" ? 23 : 37;
}

namespace mhp3rd {

void yakumo_test_set_bundled_resource_directory(std::filesystem::path directory) {
    if (scenario == "bad_storage") return;
    std::ofstream marker(directory / "resource-marker", std::ios::binary | std::ios::trunc);
    require(static_cast<bool>(marker), "resource directory marker could not be written");
    marker << directory.string();
}

} // namespace mhp3rd

int main(int argc, char **argv) {
    require(argc >= 2, "scenario is required");
    scenario = argv[1];
    if (scenario != "no_storage") {
        require(argc >= 3, "storage path is required");
        storage = argv[2];
    }
    return yakumo_android_app_main(1, argv + 1);
}