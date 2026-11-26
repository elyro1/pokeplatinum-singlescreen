#include <simulator/sim_gui.hpp>
#include <simulator/imgui/imgui.hpp>
#include "port/gameplay/run_config.h"
#include "sim_gui_prj.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace SIM::GUI {
// Edits the loaded save's rules in place: they apply at once, and the run file keeps them
// when the game saves.
void GameplayContents()
{
    const bool active = RunConfig_IsActive();
    const bool readOnly = RunConfig_IsReadOnly();
    const bool warn = !active || readOnly;
    if (warn) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.82f, 0.25f, 1.0f));
    ImGui::TextWrapped("%s",
        !active      ? "Load a save or start a new game to edit its rules."
            : readOnly ? "This save's run file can't be read, so it plays with the default rules. The file is left "
                         "as it is. Close the game, fix or delete the .run.ini next to the save, then load it again."
                       : "These rules belong to the loaded save. Changes apply at once and are kept when you save "
                         "the game.");
    if (warn) ImGui::PopStyleColor();

    GameplayConfig *config = GameplayConfig_Get();
    ImGui::BeginChild("GameplayOptions");
    ImGui::BeginDisabled(!active || readOnly);
    const char *groups[] = {"Evolution & eggs", "Encounters & events", "Progression & prices",
                            "Moves & tutors", "Battle rules"};
    for (const char *group : groups) {
        if (!ImGui::CollapsingHeader(group, ImGuiTreeNodeFlags_DefaultOpen)) continue;
        if (!BeginSettings(group)) continue;
        for (unsigned i = 0; i < GameplayConfig_OptionCount(); ++i) {
            GameplayConfigOption option;
            GameplayConfig_GetOption(i, &option);
            if (std::strcmp(option.group, group)) continue;
            std::string description = option.description ? option.description : "";
            if (option.fixedAtNewGame) {
                if (!description.empty()) description += ' ';
                description += "Chosen at New Game; it can't be changed here.";
            }
            SettingsRow(option.label, description.empty() ? nullptr : description.c_str());
            ImGui::PushID(option.name);
            ImGui::BeginDisabled(option.fixedAtNewGame);
            unsigned value = GameplayConfig_GetOptionValue(config, i);
            if (option.isBoolean) {
                bool checked = value != 0;
                if (ImGui::Checkbox("##Value", &checked)) GameplayConfig_SetOptionValue(config, i, checked);
            } else if (option.valueNames) {
                if (ImGui::BeginCombo("##Value", option.valueNames[value])) {
                    for (unsigned n = 0; n <= option.maximum; ++n) {
                        if (ImGui::Selectable(option.valueNames[n], n == value))
                            GameplayConfig_SetOptionValue(config, i, n);
                    }
                    ImGui::EndCombo();
                }
            } else {
                int number = static_cast<int>(value);
                const int maximum = static_cast<int>(option.maximum);
                if (ImGui::SliderInt("##Value", &number, 0, maximum, "%d", ImGuiSliderFlags_AlwaysClamp))
                    GameplayConfig_SetOptionValue(config, i, std::clamp(number, 0, maximum));
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Range: 0-%u. Ctrl+click to type an exact value.", option.maximum);
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndDisabled();
    ImGui::EndChild();
}
}
