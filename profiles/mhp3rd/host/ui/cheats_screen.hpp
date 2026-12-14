#pragma once

#include <string>

namespace mhp3rd::ui {

// The standalone Cheats page's CWCheat importer and list. The parser/executor lives in
// cheats/; this file only owns the menu state and file selection.
void cheats_rows();
[[nodiscard]] bool cheats_screen_open();
bool cheats_screen(bool back);
[[nodiscard]] std::string cheats_screen_path();

} // namespace mhp3rd::ui
