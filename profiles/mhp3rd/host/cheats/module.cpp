#include "cheats_module.hpp"

#include "cheats/code_patches.hpp"
#include "cheats/cwcheat.hpp"
#include "psprecomp/elf32.hpp"

namespace mhp3rd::cheats {

RuntimeSession::RuntimeSession(psprecomp::Runtime &runtime, const psprecomp::Elf32Image &elf, std::uint32_t load_base) {
    CodePatches &patches = code_patches();
    patches.clear_ranges();
    for (std::size_t i = 0; i < elf.segments().size(); ++i) {
        const psprecomp::ElfSegment &segment = elf.segments()[i];
        if (segment.type == 1u && (segment.flags & 1u) != 0u)
            patches.add_executable_range(elf.segment_runtime_address(i, load_base), segment.file_size);
    }
    patches.bind(runtime);
}

RuntimeSession::~RuntimeSession() {
    code_patches().clear_ranges();
}

void observe_code_registration(
    psprecomp::Runtime &, std::uint32_t address, psprecomp::RegisteredFunction, std::string_view name) {
    if (!name.starts_with("recomp_unit_")) code_patches().protect_range(address, 8u);
}

void protect_native_code(std::uint32_t address, std::size_t bytes) {
    code_patches().add_native_range(address, bytes);
}

void sync_overlay_code(const game::Ram &ram) {
    code_patches().sync_overlays(ram);
}

bool apply_frame(game::Ram &ram, std::uint32_t buttons, bool allowed) {
    frame(ram, buttons, allowed);
    return code_patches().take_restored();
}

} // namespace mhp3rd::cheats
