#include <simulator/sim_gui.hpp>
#include <simulator/imgui/imgui.hpp>

#include "sim_gui_prj.hpp"
#include "port/assets/follower_assets.h"
#include "port/config/sim_config_prj.h"
#include "port/gameplay/run_config.h"
#include "port/visuals/rare_events.h"
extern "C" {
#include "rtc.h"
}

#include <algorithm>
#include <cstdio>

namespace SIM::GUI {

static void DiscoveryJournal(bool sprites, bool movingWeather)
{
    SettingsRow("Discovery journal");
    const unsigned seen = RunConfig_IsActive() ? RunConfig_Get()->discoveries : 0;
    int total = 0;
    for (int id = 1; id < RARE_END; id++) {
        total += (seen & RareEvents_Bit(id)) != 0;
    }
    char label[64];
    snprintf(label, sizeof(label), "View journal (%d/%d)###ViewJournal", total, RARE_END - 1);
    if (ImGui::Button(label)) ImGui::OpenPopup("Discoveries");
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(std::min(screen.x * 0.9f, ImGui::GetFontSize() * 37),
                                    std::min(screen.y * 0.85f, ImGui::GetFontSize() * 40)));
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopup("Discoveries")) return;
    RTCDate date;
    RTCTime time;
    GetCurrentDateTime(&date, &time);
    const int day = RTC_ConvertDateToDay(&date);
    ImGui::AlignTextToFramePadding();
    ImGui::Text("Discoveries   %d / %d", total, RARE_END - 1);
    ImGui::SameLine();
    if (ImGui::Button("Done")) ImGui::CloseCurrentPopup();
    const bool compact = ImGui::GetContentRegionAvail().y < ImGui::GetFontSize() * 15;
    if (compact) ImGui::BeginChild("Sightings");
    ImGui::TextWrapped("Get close to record a sighting. Weather can change what appears.");
    if (!RunConfig_IsActive() || RunConfig_IsReadOnly())
        ImGui::TextWrapped("A writable save is needed to keep discoveries.");
    else
        ImGui::TextWrapped("Save your game to keep discoveries.");
    static bool todayOnly, unseenOnly;
    ImGui::Checkbox("Today only", &todayOnly);
    ImGui::SameLine();
    ImGui::Checkbox("Undiscovered only", &unseenOnly);
    if (!compact) ImGui::BeginChild("Sightings");
    bool any = false;
    for (int id = 1; id < RARE_END; id++) {
        const RareSighting &s = gRareSightings[id];
        const int days = RareEvents_DaysAway(id, day, time.hour);
        const bool discovered = seen & RareEvents_Bit(id);
        const bool needsSprites = !sprites && RareEvents_NeedsSprites(id);
        const bool needsWeather = id == RARE_STRANDED && !movingWeather;
        if ((todayOnly && (days || needsSprites || needsWeather)) || (unseenOnly && discovered)) continue;
        any = true;
        ImGui::Separator();
        ImGui::TextUnformatted(discovered ? s.name : "Undiscovered");
        if (ImGui::GetContentRegionAvail().x >= ImGui::GetFontSize() * 29) ImGui::SameLine();
        if (needsSprites) {
            ImGui::TextDisabled("Needs BW2 sprites");
        } else if (needsWeather) {
            ImGui::TextDisabled("Needs moving weather");
        } else {
            if (days) ImGui::TextDisabled("In %d day%s", days, days == 1 ? "" : "s");
            else ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.56f, 1), "Today");
            ImGui::SameLine();
            ImGui::TextDisabled("%02d:00 - %02d:00", s.start, s.end);
        }
        ImGui::TextWrapped("%s", s.clue);
    }
    if (!any) ImGui::TextWrapped("No sightings match these filters.");
    ImGui::Spacing();
    ImGui::EndChild();
    ImGui::EndPopup();
}

static void RuleHint(BOOL enabled, const char *label)
{
    if (!enabled) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.82f, 0.25f, 1.0f));
        ImGui::TextWrapped("Turn on \"%s\" in Gameplay.", label);
        ImGui::PopStyleColor();
    }
}

static void LegendaryGuides(const GameplayConfig &rules)
{
    ImGui::SeparatorText("Legendaries & mythicals");
    if (ImGui::CollapsingHeader("Hidden legendaries")) {
        RuleHint(rules.hiddenLegendaries, "Hidden legendaries");
        ImGui::TextWrapped("Beat the League and get the National Dex. Look for a Poké Ball if you play without BW2 sprites.");
        ImGui::BulletText("Mewtwo");
        ImGui::TextWrapped("Search the back of Victory Road 1F.");
        ImGui::BulletText("Lugia and Ho-Oh");
        ImGui::TextWrapped("Catch Articuno, Zapdos and Moltres, then Surf on Route 220 for Lugia.");
        ImGui::TextWrapped("%s", rules.extraRoamers
            ? "Catch Raikou, Entei and Suicune, then climb the Lost Tower on Route 209 for Ho-Oh."
            : "Find Ho-Oh at the top of the Lost Tower on Route 209. You can skip the beasts while extra roamers are off.");
        ImGui::BulletText("Groudon, Kyogre and Rayquaza");
        ImGui::TextWrapped("Catch Heatran at Stark Mountain and return to its room for Groudon. Surf in the lake on Mt. Coronet B1F for Kyogre. Catch both to find Rayquaza at Spear Pillar.");
        ImGui::TextWrapped("If you flee or knock out one of these six, beat the League again to retry.");
    }
    if (ImGui::CollapsingHeader("Oak's roaming legendaries")) {
        ImGui::TextWrapped("With the National Dex, meet Professor Oak at Pal Park. Visit his house in southern Eterna City to release Articuno, Zapdos and Moltres. Track them on the Pokétch Marking Map.");
        RuleHint(rules.extraRoamers, "More roaming legendaries");
        ImGui::TextWrapped("Catch or defeat all three birds, then speak to Oak again for Raikou, Entei and Suicune. Repeat for Latias and Latios. To bring back defeated roamers, beat the League again and revisit Oak.");
    }
    if (ImGui::CollapsingHeader("The three Regis and Regigigas")) {
        ImGui::TextWrapped("After the League, find Regirock in the Rock Peak Ruins on Route 228, Regice in the Iceberg Ruins in Mt. Coronet and Registeel in the Iron Ruins on Iron Island.");
        if (!rules.regisWithoutEventRegigigas)
            ImGui::TextWrapped("Bring an event Regigigas or enable \"Regis without event Regigigas\" in Gameplay.");
        ImGui::TextWrapped("Step on every floor dot and examine each statue. Take all three Regis to the bottom of Snowpoint Temple to awaken Regigigas.");
    }
    if (ImGui::CollapsingHeader("Dialga, Palkia and Giratina")) {
        ImGui::TextWrapped("After the League, talk to the elder in Celestic Town's north house. Bring the Adamant Orb to Spear Pillar for Dialga and the Lustrous Orb for Palkia. Leave and return between encounters.");
        ImGui::TextWrapped("Catch Giratina in the Distortion World. If you missed it, try Turnback Cave after the League.");
    }
    if (ImGui::CollapsingHeader("Uxie, Azelf and Mesprit")) {
        ImGui::TextWrapped("After the Distortion World, Surf to the caves at the centers of the lakes. Find Uxie at Lake Acuity and Azelf at Lake Valor. Meet Mesprit at Lake Verity, then track it with the Pokétch Marking Map.");
    }
    if (ImGui::CollapsingHeader("Heatran and Cresselia")) {
        ImGui::TextWrapped("Heatran - With the National Dex, finish the Stark Mountain story and speak to Buck at the Battleground in the Survival Area. Return to the innermost room of Stark Mountain.");
        ImGui::TextWrapped("Cresselia - Visit the sick boy in Canalave City and take the sailor's boat to Fullmoon Island. After you meet Cresselia, follow it on the Pokétch Marking Map.");
    }
    if (ImGui::CollapsingHeader("Darkrai, Shaymin and Arceus")) {
        RuleHint(rules.mythicalEvents, "Mythical events without Mystery Gift");
        ImGui::TextWrapped("After the League, get the National Dex and look for these key items.");
        ImGui::TextWrapped("Darkrai - Wake the sailor's son in Canalave City with the Lunar Wing from Fullmoon Island. Ask his mother for the Member Card and enter the Harbor Inn.");
        ImGui::TextWrapped("Shaymin - Get Oak's Letter from Professor Rowan in Sandgem Town. Meet Oak on Route 224 and follow the flower path.");
        ImGui::TextWrapped("Arceus - Defeat Iris on Iron Island for the Azure Flute. If a Picnicker is there instead, catch Dialga, Palkia and Giratina and talk to her. Play the flute at Spear Pillar.");
    }
    if (ImGui::CollapsingHeader("Battle Frontier gifts")) {
        RuleHint(rules.frontierBrainMythicals, "Mythicals from Frontier Brains");
        ImGui::TextWrapped("Earn a gold print to receive a Lv. 50 mythical once per facility.");
        ImGui::TextWrapped("Tower - Mew\nHall - Celebi\nArcade - Jirachi\nFactory - Deoxys\nCastle - Manaphy");
        ImGui::TextWrapped("Already earned a print? Claim missed gifts from the southwest attendant at the Exchange Service Corner.");
    }
}

void HelpContents()
{
    const auto &config = *SIM_Config_prj_GetConfig();
    if (BeginSettings("Journal")) {
        DiscoveryJournal(FollowerAssets_Ready(), config.movingWeather);
        ImGui::EndTable();
    }
    if (!config.rareWorldEvents)
        ImGui::TextWrapped("For new sightings, turn on Rare world events in General under More features.");

    const auto &rules = *GameplayConfig_Get();
    LegendaryGuides(rules);

    ImGui::SeparatorText("Gameplay");
    if (ImGui::CollapsingHeader("Finding wild Pokémon")) {
        ImGui::TextWrapped("Turn on Improved Pokétch in Speed & text. Open the encounter app and tap or press A, Left or Right to switch between land, Surf and fishing. A question mark means you haven't seen that species yet.");
        ImGui::TextWrapped("With Living world on, follow footprints to rare Pokémon. Walk up to sleeping Pokémon to start the battle while they're asleep. Running can wake them.");
    }
    if (ImGui::CollapsingHeader("Trade evolutions and held items")) {
        if (rules.tradeEvolutionLevel)
            ImGui::TextWrapped("For evolutions that normally require a trade without an item, level up to Lv. %u or higher. Adjust Trade evolution level in Gameplay to change this.", rules.tradeEvolutionLevel);
        else
            ImGui::TextWrapped("Trade evolution level is 0. Trade normally or raise this setting in Gameplay to evolve by leveling up.");
        RuleHint(rules.levelUpHeldItemEvolutions, "Held-item evolutions on level-up");
        ImGui::TextWrapped("For an item trade, give the Pokémon its required item and level it up. Evolution consumes the item.");
    }
    if (ImGui::CollapsingHeader("HMs and move tutors")) {
        RuleHint(rules.unlearnedHMs, "Use HMs without teaching them");
        ImGui::TextWrapped("Keep the HM in your Bag, earn its Badge and bring a Pokémon that can learn the move. Interact with the obstacle to use the HM.");
        RuleHint(rules.mainStoryMoveTutors, "All tutor moves on Route 212");
        ImGui::TextWrapped("The Route 212 tutor can teach moves from all three shard tutors. Turn on Free shard move tutors in Gameplay to skip the cost.");
    }
    if (ImGui::CollapsingHeader("Changing natures and IVs")) {
        RuleHint(rules.natureAndIVNPCs, "Fight Area nature and IV NPCs");
        ImGui::TextWrapped("Visit the two trainers by the Fight Area docks. One changes natures. The other sets IVs for your chosen Hidden Power type. Choose Dark for 31 in every stat.");
    }
}
}
