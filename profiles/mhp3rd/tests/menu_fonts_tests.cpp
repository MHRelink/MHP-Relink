#include "ui/menu_fonts.hpp"

#include "app_paths.hpp"
#include "platform/utf8_path.hpp"

#include "imgui.h"

#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

// An original square glyph mapped to Latin A and optionally Simplified Chinese.
std::array<unsigned char, 640> fixture_font(bool chinese) {
    std::array<unsigned char, 640> data{};
    const auto u16 = [&](int at, unsigned value) {
        data[at] = static_cast<unsigned char>(value >> 8);
        data[at + 1] = static_cast<unsigned char>(value);
    };
    const auto u32 = [&](int at, unsigned value) {
        u16(at, value >> 16);
        u16(at + 2, value);
    };
    u32(0, 0x00010000);
    u16(4, 7);
    const char *tags[] = {"cmap", "head", "hhea", "hmtx", "maxp", "loca", "glyf"};
    const unsigned offsets[] = {128, 416, 480, 528, 544, 560, 576};
    const unsigned lengths[] = {44, 54, 36, 8, 6, 12, 34};
    for (int i = 0; i < 7; ++i) {
        std::memcpy(data.data() + 12 + i * 16, tags[i], 4);
        u32(20 + i * 16, offsets[i]);
        u32(24 + i * 16, lengths[i]);
    }
    u16(130, 1);
    u16(132, 3);
    u16(134, 1);
    u32(136, 12);
    u16(140, 4);
    u16(142, 40);
    u16(146, 6);
    u16(148, 4);
    u16(150, 1);
    u16(152, 2);
    const unsigned codes[] = {'A', chinese ? 0x7B80u : 0x42u, 0xFFFF};
    for (int i = 0; i < 3; ++i) {
        u16(154 + i * 2, codes[i]);
        u16(162 + i * 2, codes[i]);
        u16(168 + i * 2, (i == 2 ? 0u : 1u) - codes[i]);
    }
    u16(434, 20);
    u16(466, 1);
    u16(484, 20);
    u16(514, 2);
    u16(528, 20);
    u16(532, 20);
    u16(548, 2);
    u32(568, 34);
    u16(576, 1);
    u16(582, 20);
    u16(584, 20);
    u16(586, 3);
    for (int i = 0; i < 4; ++i) data[590 + i] = 1;
    u16(596, 20);
    u16(600, 0u - 20u);
    u16(606, 20);
    return data;
}

void write_font(const std::filesystem::path &path, bool chinese) {
    const auto data = fixture_font(chinese);
    std::ofstream stream(path, std::ios::binary);
    stream.write(reinterpret_cast<const char *>(data.data()), data.size());
    require(stream.good(), "write original font fixture");
}

void set_font(const std::filesystem::path &path) {
#if defined(_WIN32)
    _wputenv_s(L"MHP3RD_UI_FONT", path.c_str());
#else
    setenv("MHP3RD_UI_FONT", path.c_str(), 1);
#endif
}

} // namespace

int main() {
    const auto sandbox = std::filesystem::current_path() /
        ("menu-font-fixture-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    bool created = false;
    try {
        created = std::filesystem::create_directory(sandbox);
        require(created, "create private font fixture directory");
        std::filesystem::create_directories(sandbox / "fonts");
        write_font(sandbox / "latin.ttf", false);
        write_font(sandbox / "fonts/cjk.ttf", true);
        mhp3rd::set_bundled_resource_directory(sandbox);
        set_font(sandbox / "latin.ttf");
        ImGui::CreateContext();
        mhp3rd::ui::load_menu_fonts();
        ImFontAtlas &atlas = *ImGui::GetIO().Fonts;
        require(atlas.Fonts.Size == 1, "CJK fallback shares the existing menu face");
        require(std::strstr(atlas.Sources[0].Name, "latin.ttf") != nullptr, "custom Latin face remains first");
        require(atlas.Fonts[0]->IsGlyphInFont('A'), "Latin glyph remains available");
        require(atlas.Fonts[0]->IsGlyphInFont(0x7B80), "Simplified Chinese glyph comes from a fallback");
        const ImFontGlyph *glyph = atlas.Fonts[0]->GetFontBaked(24.0f)->FindGlyphNoFallback(0x7B80);
        require(glyph != nullptr && glyph->X1 > glyph->X0 && glyph->Y1 > glyph->Y0, "Chinese glyph rasterizes");
        ImGui::DestroyContext();

        set_font(sandbox / "missing.ttf");
        ImGui::CreateContext();
        mhp3rd::ui::load_menu_fonts();
        require(ImGui::GetIO().Fonts->Fonts.Size == 1, "missing override retains one usable menu face");
        require(ImGui::GetIO().Fonts->Fonts[0]->IsGlyphInFont('A'), "missing override keeps Latin text readable");
        require(ImGui::GetIO().Fonts->Fonts[0]->IsGlyphInFont(0x7B80), "missing override keeps Chinese readable");
        ImGui::DestroyContext();
        set_font({});
        mhp3rd::set_bundled_resource_directory({});
        if (created) std::filesystem::remove_all(sandbox);
        std::cout << "Menu font contracts passed\n";
        return 0;
    } catch (const std::exception &error) {
        if (ImGui::GetCurrentContext() != nullptr) ImGui::DestroyContext();
        if (created) std::filesystem::remove_all(sandbox);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
