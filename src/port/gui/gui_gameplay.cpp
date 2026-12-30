#include <simulator/sim_gui.hpp>
#include <simulator/imgui/imgui.hpp>
#include "port/gameplay/run_config.h"
#include "port/gameplay/spoiler_log.h"
#include "port/gameplay/world_seed.h"
#include "sim_gui_prj.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace SIM::GUI {
// The code to share a randomized run's world, and the spoiler log.
static void WorldContents()
{
    WorldCode world;
    WorldCode_FromRun(RunConfig_Get(), &world);
    if (world.version == 0 || !WorldCode_AnyRandomizer(&world)) return;

    static std::string sLogMessage;
    static std::string sLogCode;
    char code[WORLD_CODE_LENGTH + 1];
    WorldCode_Format(&world, code);
    if (sLogCode != code) {
        sLogCode = code;
        sLogMessage.clear();
    }

    ImGui::AlignTextToFramePadding();
    ImGui::Text("World code: %s", code);
    ImGui::SameLine();
    if (ImGui::Button("Copy")) ImGui::SetClipboardText(code);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Enter it at New Game to play the same world. It holds the randomizers, level cap,\n"
                          "missing wild Pokemon and Nuzlocke rules. Other options stay each player's own.");
    ImGui::SameLine();
    if (ImGui::Button("Write spoiler log")) {
        char path[1024];
        sLogMessage = SpoilerLog_Write(path, sizeof(path)) ? std::string("Saved as ") + path : "The spoiler log couldn't be written.";
    }
    if (!sLogMessage.empty()) ImGui::TextWrapped("%s", sLogMessage.c_str());
}

// Edits the loaded save's rules in place: they apply at once, and the run file keeps them
// when the game saves.
void GameplayContents()
{
    const bool active = RunConfig_IsActive();
    const bool readOnly = RunConfig_IsReadOnly();
    const bool warn = !active || readOnly;
    if (warn) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.82f, 0.25f, 1.0f));
    if (readOnly)
        ImGui::TextWrapped("%s It plays with the default rules, and the file is left as it is. Close the game and "
                           "fix the .run.ini next to the save, or delete it to go on with the default rules.", RunConfig_ReadOnlyReason());
    else ImGui::TextWrapped("%s",
        !active      ? "Load a save or start a new game to edit its rules."
                     : "Changes apply now. Save in-game to keep them.");
    if (warn) ImGui::PopStyleColor();
    if (active && !readOnly) WorldContents();
    const bool shared = active && RunConfig_Get()->sharedWorld;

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
            const bool fixedByCode = shared && WorldCode_FixesOption(option.name);
            const char *note = nullptr;
            if (fixedByCode) note = "Set by the world code.";
            else if (option.fixedAtNewGame) note = "New Game only.";
            else if (!std::strcmp(option.name, "tradeEvolutionLevel")) note = option.description;
            else if (!std::strcmp(option.name, "expCap")) note = "Hard stops EXP at the cap. Soft reduces it.";
            else if (!std::strcmp(option.name, "battleBerries")) note = option.description;
            SettingsRow(option.label, note);
            ImGui::PushID(option.name);
            ImGui::BeginDisabled(option.fixedAtNewGame || fixedByCode);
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
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                const bool slider = !option.isBoolean && !option.valueNames;
                const bool showDescription = option.description && option.description != note;
                if (showDescription || slider) {
                    ImGui::BeginTooltip();
                    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 25);
                    if (showDescription) ImGui::TextUnformatted(option.description);
                    if (slider) ImGui::Text("0-%u. Ctrl+click to type.", option.maximum);
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }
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
