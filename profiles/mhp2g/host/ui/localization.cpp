#include "ui/localization.hpp"

#if defined(MHP3RD_UI_ZH_CN)
#include "ui/locales/zh_cn.hpp"
#endif

#include <unordered_map>
#include <iterator>

namespace mhp3rd::ui::localization {

std::span<const Language> languages() {
    static constexpr Language available[] = {
        {"en", "English"},
#if defined(MHP3RD_UI_ZH_CN)
        kSimplifiedChineseLanguage,
#endif
    };
    return available;
}

std::string translate(std::string_view source, std::string_view language) {
#if defined(MHP3RD_UI_ZH_CN)
    if (language == kSimplifiedChineseLanguage.code) {
        static const std::unordered_map<std::string_view, std::string_view> catalog(
            std::begin(kSimplifiedChinese), std::end(kSimplifiedChinese));
        const auto hidden = source.find("##");
        const auto found = catalog.find(source.substr(0, hidden));
        if (found != catalog.end()) {
            std::string translated(found->second);
            if (hidden != std::string_view::npos) translated += source.substr(hidden);
            return translated;
        }
    }
#else
    (void)language;
#endif
    return std::string(source);
}

} // namespace mhp3rd::ui::localization
