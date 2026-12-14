#include "ui/menu_fonts.hpp"

#include "app_paths.hpp"
#include "platform/utf8_path.hpp"

#include "imgui.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace mhp3rd::ui {
namespace {

// Keep the Latin face, with Chinese and Japanese faces for missing glyphs.
const char *const kTextFonts[] = {
    "/System/Library/Fonts/SFNS.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
    "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
    "/usr/share/fonts/noto/NotoSans-Regular.ttf",
    "/usr/share/fonts/google-noto/NotoSans-Regular.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
    "/usr/share/fonts/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
    "C:/Windows/Fonts/arial.ttf",
};
const char *const kChineseFonts[] = {
    "/System/Library/Fonts/PingFang.ttc",
    "/System/Library/Fonts/STHeiti Light.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJKsc-Regular.otf",
    "/usr/share/fonts/noto-cjk/NotoSansCJKsc-Regular.otf",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
    "/run/host/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    "/run/host/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/run/host/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
    "C:/Windows/Fonts/msyh.ttc",
    "C:/Windows/Fonts/simsun.ttc",
};
const char *const kJapaneseFonts[] = {
    "/System/Library/Fonts/ヒラギノ角ゴシック W4.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
    "/run/host/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    "/run/host/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/run/host/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
    "C:/Windows/Fonts/meiryo.ttc",
    "C:/Windows/Fonts/msgothic.ttc",
};

bool exists(const char *path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(path_from_utf8(path), ec);
}

} // namespace

void load_menu_fonts() {
    ImGuiIO &io = ImGui::GetIO();
    // Dear ImGui opens font files by UTF-8 name on every platform.
    const std::optional<std::string> ui_font = environment_utf8("MHP3RD_UI_FONT");
    const char *text_font = ui_font ? ui_font->c_str() : nullptr;
    if (text_font != nullptr && !exists(text_font)) {
        std::cout << "[ui] MHP3RD_UI_FONT " << text_font << " not found\n";
        text_font = nullptr;
    }
    for (const char *candidate : kTextFonts) {
        if (text_font != nullptr) break;
        if (exists(candidate)) text_font = candidate;
    }
    ImFont *font = text_font != nullptr ? io.Fonts->AddFontFromFileTTF(text_font) : nullptr;
    std::vector<std::string> bundled;
    for (const std::filesystem::path &path : bundled_fonts()) bundled.push_back(path_to_utf8(path));
    // The release's CJK font also supplies Latin when no system face is available.
    if (font == nullptr)
        for (const std::string &candidate : bundled) {
            font = io.Fonts->AddFontFromFileTTF(candidate.c_str());
            if (font != nullptr) {
                text_font = candidate.c_str();
                break;
            }
        }
    if (font == nullptr) {
        io.Fonts->AddFontDefaultVector();
        std::cout << "[ui] no system font found; using Dear ImGui's own\n";
    }
    std::vector<std::string> loaded;
    if (text_font != nullptr && font != nullptr) loaded.emplace_back(text_font);
    const auto merge_first = [&](auto &system) {
        std::vector<std::string> candidates(std::begin(system), std::end(system));
        candidates.insert(candidates.end(), bundled.begin(), bundled.end());
        for (const std::string &candidate : candidates) {
            if (std::find(loaded.begin(), loaded.end(), candidate) != loaded.end()) break;
            if (!exists(candidate.c_str())) continue;
            ImFontConfig merge;
            merge.MergeMode = true;
            if (io.Fonts->AddFontFromFileTTF(candidate.c_str(), 0.0f, &merge) == nullptr) continue;
            loaded.push_back(candidate);
            break;
        }
    };
    // Prefer a Chinese system face before falling back to Japanese CJK glyphs.
    merge_first(kChineseFonts);
    merge_first(kJapaneseFonts);
}

} // namespace mhp3rd::ui
