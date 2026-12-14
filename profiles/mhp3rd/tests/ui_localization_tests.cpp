#include "ui/localization.hpp"
#if defined(MHP3RD_UI_ZH_CN)
#include "ui/locales/zh_cn.hpp"
#endif

#include <iostream>
#include <set>
#include <string>
#include <utility>

namespace {
int failures{};
void expect(bool ok, const char *message) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}
} // namespace

int main() {
    using namespace mhp3rd::ui::localization;
    expect(languages().front().code == "en", "English is always available first");
    expect(translate("Video", "en") == "Video", "English preserves source labels");
    expect(translate("Video", "unknown") == "Video", "unknown language falls back to English");
    expect(translate("Video", "") == "Video", "empty language falls back to English");
    expect(translate("", "zh-CN").empty(), "empty text stays empty");
    expect(translate("New untranslated setting", "zh-CN") == "New untranslated setting",
        "missing entries fall back to English");
    expect(translate("##internal_id", "zh-CN") == "##internal_id", "hidden-only IDs remain intact");
    expect(translate("Unknown##id", "zh-CN") == "Unknown##id", "unknown labels retain hidden IDs");
    expect(translate("D:/saves/hunter.dat", "zh-CN") == "D:/saves/hunter.dat", "paths are unchanged");
    const std::string sliced = "Video trailing bytes";
#if defined(MHP3RD_UI_ZH_CN)
    expect(languages().size() == 2 && languages()[1].code == "zh-CN" && languages()[1].name == "简体中文",
        "Simplified Chinese is selectable by its native name");
    expect(translate("Video", "zh-CN") == "画面", "video tab is translated");
    expect(translate("Video##same_id", "zh-CN") == "画面##same_id", "translation retains widget identity suffix");
    expect(translate("Video###same_id", "zh-CN") == "画面###same_id", "triple-hash stable IDs are preserved");
    expect(translate("Original Project", "zh-CN") == "原项目" && translate("Original Authors", "zh-CN") == "原作者" &&
            translate("Modified by", "zh-CN") == "修改作者",
        "original and modification credits have distinct translated labels");
    expect(translate("MHP3-Relink", "zh-CN") == "MHP3-Relink" &&
            translate("Yakumo / TeamGDB", "zh-CN") == "Yakumo / TeamGDB",
        "display branding and original project credits retain their names");
    expect(translate("Import Save ZIP…", "zh-CN") == "导入存档 ZIP…" &&
            translate("Choose another ZIP", "zh-CN") == "选择其他 ZIP 文件",
        "the save archive action and retry prompt identify ZIP files");
    expect(translate("Game data", "zh-CN") == "角色存档" && translate("Downloaded quests", "zh-CN") == "配信任务",
        "save import distinguishes character saves from downloaded quests");
    expect(translate("Saves › Review Import", "zh-CN") == "存档 › 确认导入" &&
            translate("Saves › Imported", "zh-CN") == "存档 › 导入结果",
        "the review and result screens have distinct translated titles");
    expect(translate("Replace and import", "zh-CN") == "替换并导入" &&
            translate("Imported; the old save was kept", "zh-CN") == "已导入，原存档已保留",
        "save replacement and retention are explicit in Chinese");
    expect(translate("Cannot read the save ZIP. Choose a valid MHP3rd save ZIP up to 16 MiB.", "zh-CN") ==
            "无法读取存档压缩包。请选择不超过 16 MiB 的有效 MHP3rd 存档 ZIP。",
        "ZIP read errors retain the archive size limit");
    expect(translate("Cannot be imported: ", "zh-CN") +
                translate(
                    "MHP3RD.BIN is damaged or does not belong to this game: it does not match its hash.", "zh-CN") ==
            "无法导入：MHP3RD.BIN 与 PARAM.SFO 的校验值不匹配，请检查存档文件是否配套。",
        "a rejected save tells the player which two files must match");
    expect(translate("Touch layout", "zh-CN") == "触控布局", "Action touch editor title is translated");
    expect(translate("Opacity", "zh-CN") == "不透明度", "touch editor opacity is translated");
    expect(translate("Size of all", "zh-CN") == "整体大小", "touch editor global size is translated");
    expect(translate("Panel", "zh-CN") == "设置面板" && translate("Top", "zh-CN") == "顶部",
        "touch editor panel label and dynamic position value are translated");
    const std::string button_label = std::string("D-pad Up") + "##touch_button_" + std::to_string(16);
    expect(translate(button_label, "zh-CN") == "方向键上##touch_button_16",
        "runtime combination picker labels translate without changing their generated IDs");
    expect(translate("Combination 1", "zh-CN") == "组合键 1", "selected combination title is translated");
    expect(translate("Back##touch_editor_back", "zh-CN") == "返回##touch_editor_back" &&
            translate("Back##hud_editor_back", "zh-CN") == "返回##hud_editor_back",
        "both layout editors retain their source back-button identities");
    expect(translate("△ + ○", "zh-CN") == "△ + ○" && translate("R3", "zh-CN") == "R3" &&
            translate("0x1234", "zh-CN") == "0x1234",
        "physical button symbols and custom button masks stay literal");
    for (const auto &[source, chinese] :
        {
            std::pair{"Keep both: one press does both. The warning goes away until MHP3-Relink starts again.",
                "保留两者：按下一次会同时触发两个动作。重新启动 MHP3-Relink 前不再显示此警告。"},
            std::pair{
                "The hunter shows it the next time the game loads these models: at the item box (Manage Equipment), change to other equipment and back, or restart MHP3-Relink. Putting on what the hunter already wears, or moving between the village and the Guild Hall, keeps the models already loaded.",
                "游戏下次加载这些模型时才会显示更改：请在道具箱的装备管理中换上其他装备再换回，或重启 MHP3-Relink。重新装备当前装备，或往返村庄与集会所，都会继续使用已加载的模型。"},
            std::pair{"Copy into MHP3-Relink's data folder", "复制到 MHP3-Relink 数据文件夹"},
            std::pair{"Permanently remove the texture pack installed in MHP3-Relink's data folder?",
                "确定永久移除安装在 MHP3-Relink 数据文件夹中的纹理包吗？"},
            std::pair{
                "Import: choose a translation file (.lang) you downloaded. It is copied into MHP3-Relink's translations folder, then appears under Game text language above.",
                "导入：选择已下载的翻译文件（.lang）。文件会复制到 MHP3-Relink 的 translations 文件夹，并显示在上方的游戏文本语言选项中。"},
            std::pair{"Removed from the file. The layout stays in use until MHP3-Relink starts again.",
                "已从文件中移除。重新启动 MHP3-Relink 前仍会继续使用此布局。"},
            std::pair{"Copies the save into MHP3-Relink.", "将此存档复制到 MHP3-Relink。"},
            std::pair{"Copies the saves into MHP3-Relink.", "将这些存档复制到 MHP3-Relink。"},
            std::pair{" The save it replaces is not deleted: it moves to the saves folder's .backup folder.",
                "被替换的存档不会删除，而会移至存档目录中的 .backup 文件夹。"},
            std::pair{" The saves they replace are not deleted: they move to the saves folder's .backup folder.",
                "被替换的存档不会删除，而会移至存档目录中的 .backup 文件夹。"},
            std::pair{"This is the first start of MHP3-Relink ", "这是首次启动 MHP3-Relink "},
            std::pair{
                ". Before you play, make a copy of your saves: a new version, an import or a crash while saving could damage them, and a backup is the only way to get them back.",
                "。开始游戏前，请先备份存档：新版本、导入操作或保存时发生崩溃都可能损坏存档，只有备份才能帮助恢复。"},
        }) {
        const std::string message = std::string("branded menu text has the expected translation: ") + source;
        expect(translate(source, "zh-CN") == chinese, message.c_str());
        expect(translate(source, "en") == source, "branded menu text preserves the original English");
    }
    expect(translate(std::string_view(sliced.data(), 5), "zh-CN") == "画面", "lookup respects string-view boundaries");
    std::set<std::string_view> keys;
    for (const auto &[source, chinese] : kSimplifiedChinese) {
        expect(!source.empty() && !chinese.empty(), "catalog entries are nonempty");
        expect(keys.insert(source).second, "catalog source keys are unique");
        const std::string reachable = "catalog lookup failed: " + std::string(source) + " => " + std::string(chinese);
        expect(translate(source, "zh-CN") == chinese, reachable.c_str());
        expect(translate(source, "en") == source, "every English entry remains unchanged");
    }
    for (const char *text :
        {"Audio", "Controls", "Network", "QoL", "Mods", "System", "Paused", "Interface Language", "Resolution",
            "Aspect Ratio", "Scaling Filter", "Texture Filter", "UI Textures", "Hide HUD", "On", "Off", "Select",
            "Change", "Back", "Resume", "Setup", "Welcome to MHP3-Relink", "Choose disc image", "Choose the disc image",
            "Disc image found", "Keep a copy, or use the image where it is?", "Copy it into MHP3-Relink's data folder",
            "Use it where it is", "Choose another file", "This file can't be used", "Not enough free space", "All set",
            "The game is ready. Later starts go straight to it.", ". It passed its checks.",
            "You can also drop the .iso file onto this window.", "Copying the disc image", "Checking the disc image",
            "Preparing the executable", "Cancel", "Cancelling…", "Play",
            "Either way, the game's executable is prepared from the image into MHP3-Relink's data folder.",
            "Cancelling removes everything this step has written so far.",
            "In the game, Back, the menu button at the top of the touch controls, or L3+R3 on a gamepad (both sticks pressed) opens MHP3-Relink's menu, with the settings and the way back to this setup. Touch the screen to show the touch controls.",
            "In the game, Esc or L3+R3 (both sticks pressed) opens MHP3-Relink's menu, with the settings and the way back to this setup.",
            "Data folder"}) {
        const std::string translated = std::string("core menu text is untranslated: ") + text;
        expect(translate(text, "zh-CN") != text, translated.c_str());
    }
    for (const char *text : {"Cheats", "List", "Import", "Result", "Back to the Cheats page.", "PSP Touch Layout:",
             "Adaptive Touch Layout:", "Drag an element to move it; tap one to resize, rebind or hide it.",
             "Weapon Preview:", "Preview only. Does not change equipped gear or saved button positions.", "Presses",
             "Choose Buttons…", "Done Choosing", "Edit HUD Layout...", "Use HUD Settings", "Size", "Shown",
             "Required for navigation", "Floating Stick", "Reset this element", "Remove Combination", "Choose another",
             "Quest", "Village", "Interfaces", "Layout", "Add Combination", "Eight buttons already added", "Bottom",
             "Left", "Right", "Reset the whole layout", "Stick", "Item pouch", "D-pad Down", "D-pad Left",
             "D-pad Right", "Attack", "Second attack", "Combined attack", "Evade", "Use / sheathe", "Guard", "Special",
             "Pause (menu)", "Start", "Swipe area", "D-Pad", "D-Pad Toggle", "Triangle", "Circle", "Cross", "Square",
             "Menu", "Combination 2", "Combination 3", "Combination 4", "Combination 5", "Combination 6",
             "Combination 7", "Combination 8", "Movement Stick", "Attack Selector", "Alternate / Ammunition",
             "Special / Sprint", "Interact / Sheathe", "Items / HUD", "R3 / Lock-On", "Commands", "Game Menu",
             "L / Previous Page", "Interface / Auto", "Left Fire Button", "MHP3-Relink Menu", "Previous Page", "Camera",
             "Ordinary Buttons", "HUD Layout:", "Enter a quest to preview the game's HUD.", "Block", "Move Block",
             "Block Scale", "Reset This Block", "Restore HUD Defaults", "Status", "Map", "Items"}) {
        const std::string translated = std::string("layout editor text is untranslated: ") + text;
        expect(translate(text, "zh-CN") != text, translated.c_str());
    }
    for (const char *text :
        {"MHP3-Relink plays ", " from your own copy of the game. It needs the disc image of the game's PSP disc, ",
            ", as an .iso file: the PlayStation 3 release carries it.",
            "Choose the image next, in Android's file picker. MHP3-Relink copies it into its own storage (an app cannot keep reading a file elsewhere), checks that it is the right release and prepares the game from it. The copy needs about 1.3 GB of free space, besides the 0.8 GB the app takes; once it is made, the original can be deleted. Nothing is downloaded.",
            "Choose the image next. MHP3-Relink checks that it is the right release, prepares the game from it and, unless you choose otherwise, copies it into its data folder so the game keeps working if the original is moved or deleted. Nothing is downloaded.",
            ". Removable drives and SD cards are listed next to Home.",
            "Recommended. The game keeps working if the original is moved or deleted. Needs ", "; ", " free",
            "Not enough free space: the copy needs ", " and ", " is free in the data folder.", "Saves ",
            ". The image must then stay where it is; if it moves, MHP3-Relink asks you to set up again.", " of ",
            "About ", " s left", " is the only release supported.", "Look for the .iso image of ",
            "MHP3-Relink supports only ", ", as an unmodified, uncompressed .iso image."}) {
        const std::string translated = std::string("setup text is untranslated: ") + text;
        expect(translate(text, "zh-CN") != text, translated.c_str());
    }
#else
    expect(languages().size() == 1, "disabled Chinese module offers only English");
    expect(translate("Video", "zh-CN") == "Video", "removed Chinese module falls back to English");
    expect(
        translate(std::string_view(sliced.data(), 5), "zh-CN") == "Video", "fallback respects string-view boundaries");
#endif
    return failures ? 1 : 0;
}
