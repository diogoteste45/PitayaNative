// SPDX-License-Identifier: GPL-2.0-or-later
extern "C" JNIEXPORT jboolean JNICALL
Java_org_vita3k_emulator_NativeLib_setPitayaUpscaling(JNIEnv *, jclass, jboolean enable) {
    auto *emuenv = get_emuenv();
    if (!emuenv)
        return JNI_FALSE;

    Config desired_cfg;
    desired_cfg = emuenv->cfg;
    auto &desired = desired_cfg.current_config;
    if (enable && desired.backend_renderer != "Vulkan")
        return JNI_FALSE;
    if (enable && emuenv->renderer &&
        !(emuenv->renderer->get_supported_filters() & static_cast<int>(renderer::Filter::FSR)))
        return JNI_FALSE;

    desired.screen_filter = enable ? "FSR" : "Bilinear";
    app::commit_settings(*emuenv, desired_cfg, {});
    return JNI_TRUE;
}
