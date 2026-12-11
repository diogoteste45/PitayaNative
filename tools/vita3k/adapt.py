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
