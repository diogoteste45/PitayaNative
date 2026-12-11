// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <imgui.h>

static void draw_pitaya_sidebar(EmuEnvState &emuenv, bool &open) {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float width = screen.x * 0.44f;
    const ImVec4 accent(0.95f, 0.37f, 0.62f, 1.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.27f, 0.13f, 0.23f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.10f, 0.07f, 0.13f, 0.98f));
    ImGui::SetNextWindowPos(ImVec2(screen.x - 12.0f, 12.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    if (open)
        ImGui::SetNextWindowSize(ImVec2(width, screen.y - 24.0f));
    else
        ImGui::SetNextWindowSize(ImVec2(0, 0));

    if (ImGui::Begin("##pitaya_sidebar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings)) {
        if (!open) {
            if (ImGui::Button("Pitaya"))
                open = true;
        } else {
            ImGui::TextColored(accent, "Pitaya / Ajustes de jogo");
            if (ImGui::Button("Fechar painel"))
                open = false;
            ImGui::Separator();
            if (ImGui::BeginTabBar("##pitaya_tabs")) {
                if (ImGui::BeginTabItem("Desempenho")) {
                    if (ImGui::Checkbox("Mostrar HUD de FPS", &emuenv.cfg.performance_overlay))
                        config::serialize_config(emuenv.cfg, emuenv.cfg.config_path);
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Gráficos")) {
                    const bool fsr_supported = emuenv.renderer->get_supported_filters() & static_cast<int>(renderer::Filter::FSR);
                    auto &filter = emuenv.cfg.current_config.screen_filter;
                    ImGui::Text("Filtro atual: %s", filter.c_str());
                    ImGui::BeginDisabled(!fsr_supported);
                    if (ImGui::Button("Ativar FSR")) {
                        filter = "FSR";
                        emuenv.renderer->set_screen_filter(filter);
                    }
                    ImGui::EndDisabled();
                    if (!fsr_supported)
                        ImGui::TextWrapped("FSR indisponível neste renderizador ou driver.");
                    if (ImGui::Button("Usar bilinear")) {
                        filter = "Bilinear";
                        emuenv.renderer->set_screen_filter(filter);
                    }
                    ImGui::TextWrapped("A troca de filtro vale para esta sessão.");
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
}
