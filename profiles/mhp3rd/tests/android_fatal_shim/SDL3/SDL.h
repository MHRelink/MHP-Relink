#pragma once

// Only the external calls consumed by the fatal-log contracts; no SDL startup.
#include <cstdint>
#include <ctime>

constexpr std::uint32_t SDL_MESSAGEBOX_ERROR = 0x10;
constexpr std::uint32_t SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT = 1;
constexpr std::uint32_t SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT = 2;
struct SDL_MessageBoxButtonData {
    std::uint32_t flags;
    int buttonID;
    const char *text;
};
struct SDL_MessageBoxData {
    std::uint32_t flags;
    void *window;
    const char *title;
    const char *message;
    int numbuttons;
    const SDL_MessageBoxButtonData *buttons;
    const void *colorScheme;
};
extern "C" int SDL_GetAndroidSDKVersion();
extern "C" const char *SDL_GetAndroidInternalStoragePath();
extern "C" bool SDL_ShowMessageBox(const SDL_MessageBoxData *data, int *pressed);

#if defined(_MSC_VER)
inline std::tm *localtime_r(const std::time_t *time, std::tm *result) {
    return localtime_s(result, time) == 0 ? result : nullptr;
}
#endif
