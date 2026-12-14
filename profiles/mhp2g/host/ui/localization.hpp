#pragma once

#include <span>
#include <string>
#include <string_view>

// Host interface text only; game translations and saved setting keys stay independent.
namespace mhp3rd::ui::localization {

struct Language {
    std::string_view code;
    std::string_view name;
};

[[nodiscard]] std::span<const Language> languages();
// Unknown languages/entries keep the source text, including ImGui's hidden ID suffix.
[[nodiscard]] std::string translate(std::string_view source, std::string_view language);

} // namespace mhp3rd::ui::localization
