#include "ui/combat_overlay.hpp"
#include "ui/layer.hpp"
#include "ui/combat_overlay_layout.hpp"
#include "ui/widgets.hpp"
#include "game/guest_ram.hpp"
#include "game/monster_state.hpp"
#include "gpu/vulkan_renderer.hpp"
#include "settings/settings.hpp"
#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <string>

namespace mhp3rd::ui {
namespace {
struct Editor {
    bool open{}, dragging{}, focus{}, panel_left{};
    ImVec2 grab{};
};
Editor editor;
game::combat::Monsters previous;
combat_layout::Stack placement(std::size_t count) {
    const auto picture = Layer::get().renderer().game_picture();
    const auto screen = ImGui::GetIO().DisplaySize;
    const auto &s = settings::current();
    return combat_layout::place(
        {picture[0] * screen.x, picture[1] * screen.y, picture[2] * screen.x, picture[3] * screen.y},
        Layer::get().font_size() * 0.65f, count, s.monster_hp_x, s.monster_hp_y, s.monster_hp_scale);
}
void draw_bars(const game::combat::Monsters &monsters, const combat_layout::Stack &stack, bool damage_only = false) {
    if (stack.font <= 0.f) return;
    auto *draw = ImGui::GetBackgroundDrawList();
    const auto &bounds = stack.bounds;
    const float x = bounds.x, width = bounds.width, size = stack.font, padding = size * 0.4f;
    float y = bounds.y;
    for (const auto &monster : monsters) {
        const std::string name = localize(monster.large ? "Large monster " : "Small monster ") +
            std::to_string(monster.slot + 1u);
        char health[48];
        if (damage_only)
            std::snprintf(health, sizeof(health), "-%d", monster.loss);
        else if (monster.loss)
            std::snprintf(health, sizeof(health), "-%d  %d / %d", monster.loss, monster.health, monster.maximum);
        else
            std::snprintf(health, sizeof(health), "%d / %d", monster.health, monster.maximum);
        draw->AddRectFilled({x, y}, {x + width, y + stack.row}, colors::kBackdrop, padding);
        const float health_width = ImGui::GetFont()->CalcTextSizeA(size, width, 0.f, health).x;
        draw->PushClipRect({x + padding, y}, {x + width - padding - health_width - padding, y + size * 1.4f}, true);
        draw->AddText(ImGui::GetFont(), size, {x + padding, y + padding * 0.5f}, colors::kText, name.c_str());
        draw->PopClipRect();
        draw->AddText(
            ImGui::GetFont(), size, {x + width - padding - health_width, y + padding * 0.5f},
            monster.loss ? IM_COL32(255, 202, 96, 255) : colors::kText, health);
        if (damage_only) {
            y += stack.row + stack.gap;
            continue;
        }
        const float top = y + stack.row - padding * 1.3f, track = width - 2.f * padding;
        draw->AddRectFilled(
            {x + padding, top}, {x + width - padding, top + padding * 0.7f}, colors::kTextDisabled, 2.f);
        draw->AddRectFilled({x + padding, top},
            {x + padding + track * static_cast<float>(monster.health) / std::max(1, monster.maximum),
                top + padding * 0.7f},
            colors::kAccent, 2.f);
        y += stack.row + stack.gap;
    }
}
} // namespace

void clear_combat_overlay() {
    previous.clear();
}

void draw_combat_overlay() {
    game::read([](const game::Ram &ram) {
        const auto &s = settings::current();
        auto monsters = game::combat::read_monsters(ram);
        if (s.damage_numbers) {
            game::combat::track_loss(monsters, previous, static_cast<std::uint64_t>(ImGui::GetTime() * 1e6));
            previous = monsters;
        } else {
            previous.clear();
        }
        const bool damage_only = s.monster_hp == settings::MonsterHp::Off;
        monsters = game::combat::visible_monsters(std::move(monsters), s.monster_hp == settings::MonsterHp::Large, damage_only);
        draw_bars(monsters, placement(monsters.size()), damage_only);
    });
}

void open_hp_layout_editor() {
    editor = {};
    editor.open = editor.focus = true;
    editor.panel_left = settings::current().monster_hp_x > 0.5f;
    focus_next_row();
}
bool hp_layout_editor_open() {
    return editor.open;
}
void hp_layout_editor_frame(bool back) {
    auto &s = settings::current();
    auto &layer = Layer::get();
    auto &io = ImGui::GetIO();
    std::vector<game::combat::Monster> monsters;
    game::read([&](const game::Ram &ram) {
        monsters = game::combat::visible_monsters(game::combat::read_monsters(ram), s.monster_hp != settings::MonsterHp::All);
    });
    const bool sample = monsters.empty();
    if (sample) monsters = {{0, 0, 0, 700, 1000, 0, 0, true}, {0, 1, 0, 400, 800, 0, 0, true}, {0, 2, 0, 120, 500}};
    auto stack = placement(monsters.size());
    const auto &b = stack.bounds;
    if (!io.WantCaptureMouse && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && io.MousePos.x >= b.x &&
        io.MousePos.x <= b.x + b.width && io.MousePos.y >= b.y && io.MousePos.y <= b.y + b.height) {
        editor.dragging = true;
        editor.grab = {io.MousePos.x - b.x, io.MousePos.y - b.y};
    }
    if (editor.dragging) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            editor.dragging = false;
            settings::save();
        } else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            const auto at = combat_layout::move_to(stack, io.MousePos.x - editor.grab.x, io.MousePos.y - editor.grab.y);
            s.monster_hp_x = at[0];
            s.monster_hp_y = at[1];
            stack = placement(monsters.size());
        }
    }
    draw_bars(monsters, stack);
    const auto &bounds = stack.bounds;
    ImGui::GetBackgroundDrawList()->AddRect(
        {bounds.x, bounds.y}, {bounds.x + bounds.width, bounds.y + bounds.height}, colors::kAccent, 0.f, 0, 2.f);
    const float font = layer.font_size(), margin = font * 0.5f;
    const bool dragging = editor.dragging && ImGui::IsMouseDragging(ImGuiMouseButton_Left);
    const RowOptions rows{dragging, {}, {}};
    const float width = std::min(io.DisplaySize.x * 0.45f, font * 23.f);
    ImGui::SetNextWindowPos({editor.panel_left ? margin : io.DisplaySize.x - margin, margin}, ImGuiCond_Always,
        {editor.panel_left ? 0.f : 1.f, 0.f});
    ImGui::SetNextWindowSizeConstraints({width, 0.f}, {width, io.DisplaySize.y - 2.f * margin});
    ImGui::Begin("##hp_layout_editor", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_AlwaysAutoResize | (dragging ? ImGuiWindowFlags_NoInputs : 0));
    if (editor.focus) {
        focus_next_row();
        editor.focus = false;
    }
    heading("HP Panel Layout:");
    paragraph(
        "Drag the panels with the mouse or touch. Presets and fine adjustments also work with keyboard or gamepad.",
        colors::kTextDim);
    if (sample) paragraph("Sample panels. Enter a quest for a live preview.", colors::kTextDim);
    const int preset = combat_layout::preset(s.monster_hp_x, s.monster_hp_y);
    if (const int delta = choice_row("Position", preset < 0 ? "Custom" : combat_layout::kNames[preset], rows)) {
        const int next = (preset < 0 ? (delta > 0 ? 0 : 5) : (preset + delta + 6) % 6);
        s.monster_hp_x = combat_layout::kPresets[next][0];
        s.monster_hp_y = combat_layout::kPresets[next][1];
        settings::save();
    }
    int scale = static_cast<int>(std::lround(s.monster_hp_scale * 100.f));
    if (slider_row("Panel Scale", scale, 50, 200, 5, "%d%%",
            {dragging, {},
                "Scales the HP panels, text and bars together. Large groups automatically fit inside the game picture."})) {
        s.monster_hp_scale = static_cast<float>(scale) / 100.f;
        settings::save();
    }
    int x = static_cast<int>(std::lround(s.monster_hp_x * 100.f));
    int y = static_cast<int>(std::lround(s.monster_hp_y * 100.f));
    if (slider_row("Horizontal Position", x, 0, 100, 1, "%d%%", rows)) {
        s.monster_hp_x = static_cast<float>(x) / 100.f;
        settings::save();
    }
    if (slider_row("Vertical Position", y, 0, 100, 1, "%d%%", rows)) {
        s.monster_hp_y = static_cast<float>(y) / 100.f;
        settings::save();
    }
    if (button_row("Restore Panel Defaults", rows)) {
        s.monster_hp_x = settings::defaults().monster_hp_x;
        s.monster_hp_y = settings::defaults().monster_hp_y;
        s.monster_hp_scale = settings::defaults().monster_hp_scale;
        settings::save();
    }
    bool done = back;
    if (layer.input_device() == InputDevice::Touch) {
        done = big_button("Back##hp_layout_back", ImGui::GetContentRegionAvail().x, false, dragging) || done;
    } else
        done = button_row("Done", rows) || done;
    if (dragging)
        for (ImDrawVert &vertex : ImGui::GetWindowDrawList()->VtxBuffer) {
            const ImU32 alpha = (vertex.col >> IM_COL32_A_SHIFT) & 255u;
            vertex.col = (vertex.col & ~IM_COL32_A_MASK) | ((alpha / 4u) << IM_COL32_A_SHIFT);
        }
    ImGui::End();
    if (done) {
        editor = {};
        settings::save();
    }
}
}
