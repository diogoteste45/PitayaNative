"""Apply the Pitaya Android integration to the pinned Vita3K checkout."""
from pathlib import Path
import shutil
import sys

root = Path(sys.argv[1])
android = root / "android"
resources = android / "src/main/res"


def replace(path, old, new):
    content = path.read_text(encoding="utf-8")
    if content.count(old) != 1:
        raise SystemExit(f"Expected one integration point in {path}: {old}")
    path.write_text(content.replace(old, new), encoding="utf-8")


replace(android / "build.gradle", 'applicationId "org.vita3k.emulator"',
        'applicationId "com.pitaya.nativeapp.vita3k"')
replace(resources / "values/strings.xml", '>Vita3K</string>', '>PitayaNative (Vita3K)</string>')
shutil.copyfile(Path(__file__).with_name("pitaya_logo.xml"),
                resources / "drawable/pitaya_logo.xml")
replace(android / "src/main/AndroidManifest.xml", '@mipmap/ic_launcher',
        '@drawable/pitaya_logo')

setup = root / "vita3k/gui/src/initial_setup.cpp"
replace(
    setup,
    '    if ((setup < FINISHED) && ImGui::Button(lang["next"].c_str(), BUTTON_SIZE) || ImGui::IsKeyPressed(static_cast<ImGuiKey>(emuenv.cfg.keyboard_button_cross)))',
    '''    const bool can_advance = setup < FINISHED &&
        (setup != INSTALL_FIRMWARE || (FW_INSTALLED && FW_FONT_INSTALLED));
    ImGui::BeginDisabled(!can_advance);
    const bool next_clicked = ImGui::Button(lang["next"].c_str(), BUTTON_SIZE);
    ImGui::EndDisabled();
    if (can_advance && (next_clicked || ImGui::IsKeyPressed(static_cast<ImGuiKey>(emuenv.cfg.keyboard_button_cross))))''',
)

overlay = android / "src/main/java/org/vita3k/emulator/overlay/InputOverlay.java"
replace(overlay, "OVERLAY_TIME_BEFORE_HIDE = 10;", "OVERLAY_TIME_BEFORE_HIDE = 30;")

main = root / "vita3k/main.cpp"
shutil.copyfile(Path(__file__).with_name("pitaya_sidebar.h"), main.with_name("pitaya_sidebar.h"))
replace(main, "#include <cstdlib>", """#include <cstdlib>
#ifdef ANDROID
#include "pitaya_sidebar.h"
#endif""")
replace(main, "    while (handle_events(emuenv, gui) && !emuenv.load_exec) {",
        """#ifdef ANDROID
    bool pitaya_sidebar_open = false;
#endif
    while (handle_events(emuenv, gui) && !emuenv.load_exec) {""")
replace(main, "            gui::draw_perf_overlay(gui, emuenv);",
        """            gui::draw_perf_overlay(gui, emuenv);
#ifdef ANDROID
        if (ingame && emuenv.common_dialog.status != SCE_COMMON_DIALOG_STATUS_RUNNING)
            draw_pitaya_sidebar(emuenv, pitaya_sidebar_open);
#endif""")

# Android exposes libc getrandom from API 28.
replace(android / "build.gradle", "minSdk 24", "minSdk 28")
