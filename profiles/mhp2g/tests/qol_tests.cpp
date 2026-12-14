// Synthetic ULJM05500 memory and draw packets. Never open a user save or settings file.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <bit>
#include <cmath>
#include <limits>
#include "camera/free_camera.hpp"
#include "camera/lock_on.hpp"
#include "cheats/cwcheat.hpp"
#include "game/control_context.hpp"
#include "game/monster_state.hpp"
#include "gpu/game_hud.hpp"
#include "gpu/ge_state.hpp"
#include "settings/settings.hpp"
#include "psprecomp/runtime.hpp"

namespace mhp3rd::settings {
Settings &current() { static Settings s; return s; }
void save() {}
const char *overridden_by(const char *) { return nullptr; }
}
namespace mhp3rd::install {
std::filesystem::path user_data_directory() { return {}; }
}

int main() {
    using namespace mhp3rd;
    using namespace game::combat;
    using namespace camera;
    psprecomp::Runtime runtime;
    auto &m = runtime.memory();
    game::GuestRam ram(m);
    const auto put = [&](unsigned at, float f) { m.store32(at, std::bit_cast<unsigned>(f)); };
    constexpr unsigned task = 0x09A5A580, table = 0x09C0D3C0, cam = 0x09994A70;
    constexpr unsigned small = 0x090B9990, big = 0x090BED60;
    m.store32(task, 0x336F574D);
    m.store32(task + 8, task);
    unsigned i = 32;
    for (char c : "game_task.ovl") m.store8(task + i++, c);
    game::control_context::refresh(ram);
    m.store32(table + 80, 2);
    m.store32(table, small);
    m.store32(table + 4, small); // stale duplicate
    m.store32(table + 12, big);
    m.store16(big + 0x1E4, 3);
    m.store8(small + 0x1E8, 0x23);
    m.store8(big + 0x1E8, 1);
    m.store8(0x09BB3C20 + 0x1D0 + 0x5C, 0x4F);
    for (auto at : {small, big}) {
        m.store16(at + 0x41E, 24);
        m.store16(at + 0x2E4, 19);
        m.store32(at + 4, 3);
        put(at + 0x48, -900.f);
    }
    auto before = read_monsters(ram);
    assert(before.size() == 2 && !before[0].large && before[1].large);
    assert(visible_monsters(before, true).at(0).address == big);
    m.store16(small + 0x2E4, 6);
    auto after = read_monsters(ram);
    track_loss(after, before, 1000);
    assert(after[0].loss == 13 && after[0].until == 901000);
    assert(visible_monsters(after, false, true).size() == 1);
    m.store32(table + 80, 65538);
    assert(read_monsters(ram).empty());
    m.store32(table + 80, 2);
    assert(lock_on_monsters(m, {}).at(0).address == big);
    put(big + 0x40, 7000.f);
    assert(lock_on_monsters(m, {}).at(0).address == small);
    put(big + 0x40, 600.f);
    m.store8(big + 0x1E8, 0x23);
    m.store32(0x089C6CB4, cam);
    put(cam, 30); put(cam + 4, 65000); put(cam + 8, 480.f / 272); put(cam + 12, 1);
    m.store32(cam + 0x140, 0xFF0100);
    m.store32(cam + 0x148, 1);
    for (unsigned j : {0u, 5u, 10u, 15u}) put(cam + 0xB80 + j * 4, 1);
    lock_on_tap(); lock_on_frame(m);
    assert(lock_on_status().target == small);
    lock_on_tap(); lock_on_frame(m);
    assert(lock_on_status().target == big && m.load16(cam + 0x1D0) != 0);
    lock_on_frame(m, 0x100);
    assert(!lock_on_status().locked);
    const auto old = m.load16(cam + 0x1D2);
    m.store8(task + 32, 'x');
    game::control_context::refresh(ram);
    lock_on_frame(m, 0, 45);
    assert(read_monsters(ram).empty() && m.load16(cam + 0x1D2) == old);

    settings::current().free_camera = true;
    request_free_camera_toggle(); free_camera_update(runtime, {}, 0);
    assert(free_camera_active());
    FreeCameraRequest move;
    move.input.up = 1;
    free_camera_update(runtime, move, .25f);
    gpu::DrawCall d;
    d.view = *game_view(m);
    auto hook = free_camera_view_hook(m);
    hook(d);
    assert(d.view[13] == 0); // orthographic
    d.projection[11] = -1;
    hook(d);
    assert(std::fabs(d.view[13] + 100) < .01f);
    free_camera_leave();
    put(cam + 0xB80, std::numeric_limits<float>::quiet_NaN());
    assert(!game_view(m));

    using namespace gpu::hud;
    d.through = true;
    d.primitive = gpu::PrimitiveType::Sprites;
    d.texture = {true, 0x091527A0, 256, 256, 256, gpu::TextureFormat::Clut8};
    d.vertices.resize(2);
    const auto sprite = [&](float x, float y, float w, float h, float v) {
        d.vertices[0].position = {x, y}; d.vertices[1].position = {x + w, y + h};
        d.vertices[0].texcoord = {0, v}; d.vertices[1].texcoord = {w, v + h};
        return part(d);
    };
    begin_frame();
    assert(sprite(328, 208, 16, 8, 208) == Part::None);
    assert(sprite(8, 8, 52, 48, 32) == Part::Status && quest_visible());
    assert(sprite(316, 32, 152, 152, 0) == Part::Map);
    assert(sprite(320, 32, 128, 144, 0) == Part::Map);
    assert(sprite(328, 208, 16, 8, 208) == Part::Items);
    assert(sprite(0, 0, 480, 272, 0) == Part::None);
    begin_frame();
    assert(!quest_visible());

    cheats::CheatFile file;
    assert(cheats::parse("_S ULJM-05500\n_C0 test\n_L 0x011FF090 0x00000022\n", file));
    file.entries.at(0).enabled = true;
    assert(!cheats::execute(file, ram, 0, nullptr, false) && m.load8(0x099FF090) == 0);
    assert(cheats::execute(file, ram) == 1 && m.load8(0x099FF090) == 0x22);
}
