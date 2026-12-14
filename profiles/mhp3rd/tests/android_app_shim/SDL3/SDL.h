#pragma once

#include <cstddef>
#include <cstdint>
#include <pthread.h>
#include <vector>

using Sint64 = std::int64_t;
#define SDL_HINT_ANDROID_TRAP_BACK_BUTTON "SDL_ANDROID_TRAP_BACK_BUTTON"

struct SDL_IOStream {
    std::vector<unsigned char> data;
};

const char *yakumo_test_get_storage();
void yakumo_test_set_hint(const char *name, const char *value);
SDL_IOStream *yakumo_test_io_from_file(const char *path, const char *mode);
Sint64 yakumo_test_get_io_size(SDL_IOStream *stream);
void *yakumo_test_load_file_io(SDL_IOStream *stream, std::size_t *size, bool close_stream);
void yakumo_test_close_io(SDL_IOStream *stream);
void yakumo_test_free(void *data);