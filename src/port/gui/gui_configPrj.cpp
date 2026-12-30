#include <nitro.h>
#include <simulator/sim.h>
#include <simulator/sim_gui.hpp>
#include <simulator/imgui/imgui.hpp>

#include "sim_gui_prj.hpp"

#include "port/config/sim_config_prj.h"
#include "port/assets/follower_assets.h"
#include "port/gameplay/run_config.h"
#include "port/visuals/rare_events.h"
#include "port/visuals/bw_mon_sprites.h"
#include "port/visuals/field_lights.h"
#include "port/visuals/field_visuals.h"
#include "port/visuals/field_visual_effects.h"
#include "constants/overworld_encounters.h"
extern "C" {
#include "rtc.h"
}

#include "bwbattle/bwbattle.h"

#include <algorithm>
#include <string>

namespace SIM::GUI {

static void ConfigCheckBox(const char *label, BOOL *configVar, bool &configChanged, bool available = true)
{
    SettingsRow(label);
    bool checked = available && *configVar != FALSE;
    ImGui::PushID(configVar);
    if (ImGui::Checkbox("##Enabled", &checked)) {
        *configVar = checked ? TRUE : FALSE;
        configChanged = true;
    }
    ImGui::PopID();
}

static void DiscoveryJournal(bool sprites, bool movingWeather)
{
    SettingsRow("Discovery journal");
    const unsigned seen = RunConfig_IsActive() ? RunConfig_Get()->discoveries : 0;
    int total = 0;
    for (int id = 1; id < RARE_END; id++) {
        total += (seen & RareEvents_Bit(id)) != 0;
    }
    char label[64];
    snprintf(label, sizeof(label), "View journal (%d/%d)", total, RARE_END - 1);
    if (ImGui::Button(label)) ImGui::OpenPopup("Discoveries");
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(std::min(screen.x * 0.9f, ImGui::GetFontSize() * 37),
                                    std::min(screen.y * 0.85f, ImGui::GetFontSize() * 40)));
    if (!ImGui::BeginPopup("Discoveries")) return;
    RTCDate date;
    RTCTime time;
    GetCurrentDateTime(&date, &time);
    const int day = RTC_ConvertDateToDay(&date);
    ImGui::Text("Discoveries   %d / %d", total, RARE_END - 1);
    ImGui::TextWrapped("Get close to record a sighting. Save your game to keep it. Weather can change what appears.");
    if (!RunConfig_IsActive() || RunConfig_IsReadOnly()) ImGui::TextWrapped("A writable save is needed to keep discoveries.");
    static bool todayOnly, unseenOnly;
    ImGui::Checkbox("Today only", &todayOnly);
    ImGui::SameLine();
    ImGui::Checkbox("Undiscovered only", &unseenOnly);
    ImGui::BeginChild("Sightings");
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
        ImGui::SameLine();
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

static std::string sBw2ExtractMessage;

void BattleSpeedContents() {
    SIM_Config_prj_type * myConfig = SIM_Config_prj_GetConfig();
    bool configChanged = false;

    if (!BeginSettings("BattleSpeed")) return;
    FastForwardRow();
    ConfigCheckBox("Fast wild battle intro", &myConfig->fastWildBattleIntro, configChanged);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Shortens eligible wild battle openings with BW2 battle visuals. Applies to the next battle.");
    ImGui::BeginDisabled(!myConfig->enable60fps);
    SettingsRow("Battle pacing", "Battle effects and presentation pauses.");
    int pacing = myConfig->battlePacing;
    if (ImGui::Combo("##Pacing", &pacing, "Smooth\0Quick\0Turbo\0")) {
        myConfig->battlePacing = static_cast<BattlePacing>(pacing);
        configChanged = true;
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Smooth: original effect durations with sprite interpolation.\n"
            "Quick: 2x effects. Turbo: 3x effects, minimal pauses and near-instant fades.\n"
            "Text and HP/EXP bar speeds are independent. Requires 60 FPS.");
    }
    ImGui::EndDisabled();
    SettingsRow("Text speed", "Overrides the in-game text setting.");
    const PortSpeed textSpeeds[] = { PORT_SPEED_NORMAL, PORT_SPEED_FAST, PORT_SPEED_FASTER, PORT_SPEED_INSTANT };
    int textSpeed = myConfig->textSpeed == PORT_SPEED_NORMAL ? 0 : static_cast<int>(myConfig->textSpeed) + 1;
    if (ImGui::Combo("##TextSpeed", &textSpeed, "Normal\0Fast\0Faster\0Instant\0")) {
        myConfig->textSpeed = textSpeeds[textSpeed];
        configChanged = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Normal matches the in-game Normal text speed. Applies in and out of battle.\n"
            "Faster reveals text twice as fast as Fast.\n"
            "Instant reveals each page immediately, keeping prompts and scripted pauses.");
    }
    SettingsRow("HP/EXP bar speed", "Damage, healing and experience.");
    const PortSpeed barSpeeds[] = { PORT_SPEED_NORMAL, PORT_SPEED_FAST, PORT_SPEED_FASTER };
    int barSpeed = myConfig->battleBarSpeed == PORT_SPEED_NORMAL ? 0 : static_cast<int>(myConfig->battleBarSpeed) + 1;
    if (ImGui::Combo("##BarSpeed", &barSpeed, "Normal\0Fast\0Faster\0")) {
        myConfig->battleBarSpeed = barSpeeds[barSpeed];
        configChanged = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Normal: half the speed of Fast. Faster: shorter changes.\n"
            "Independent of battle pacing and text.");
    }
    SettingsRow("Running Shoes", "Overworld running once you have the shoes.");
    int runningShoes = myConfig->runningShoes;
    if (ImGui::Combo("##RunningShoes", &runningShoes, "Hold B to run\0Always run\0")) {
        myConfig->runningShoes = static_cast<RunningShoesMode>(runningShoes);
        configChanged = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Hold B to run: the original controls.\n"
            "Always run: like HG/SS with the shoes switched on; hold B to walk. Applies immediately.");
    }
    ConfigCheckBox("Disable low-HP beep", &myConfig->disableLowHPBeep, configChanged);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Silences the low-HP warning in Platinum and BW2 battles. Applies immediately.");
    ConfigCheckBox("Improved Pok\xC3\xA9" "tch", &myConfig->improvedPoketch, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Adds a Pok\xC3\xA9" "tch app listing the current area's wild Pok\xC3\xA9" "mon by method.\n"
            "Unseen species show as a question mark. Never saved, so turning it off removes the app.");
    }
    SettingsRow("Ask for a nickname", "Automatic naming offers for caught, hatched and received Pokemon.");
    const NicknameMode nicknameModes[] = { NICKNAME_MODE_ALWAYS, NICKNAME_MODE_NEVER, NICKNAME_MODE_ASK };
    int nicknameMode = myConfig->nicknameMode == NICKNAME_MODE_ASK ? 2 : static_cast<int>(myConfig->nicknameMode) - 1;
    if (ImGui::Combo("##NicknameMode", &nicknameMode, "Always\0Never\0Ask\0")) {
        myConfig->nicknameMode = nicknameModes[nicknameMode];
        configChanged = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Always: open the naming screen directly. Never: keep the species name.\n"
            "Ask: show the original Yes/No prompt. Applies to the next naming offer.");
    }
    ConfigCheckBox("Party Pok\xC3\xA9" "dex shortcut", &myConfig->partyPokedex, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Open a Pok\xC3\xA9" "mon's entry from the party menu.");
    }
    ConfigCheckBox("Widescreen Pok\xC3\xA9" "dex", &myConfig->widescreenPokedex, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Turn off to use the classic Pok\xC3\xA9" "dex. Applies the next time it opens.");
    }
    ConfigCheckBox("Widescreen Pok\xC3\xA9" "tch", &myConfig->widescreenPoketch, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Fill both sides with solid gray. Turn off for the usual gradient.\n"
            "Applies the next time you open the Pok\xC3\xA9" "tch.");
    }
    ConfigCheckBox("Widescreen summary", &myConfig->widescreenSummary, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Turn off to use the classic Pok\xC3\xA9" "mon summary. Applies the next time it opens.");
    }
    ConfigCheckBox("Widescreen evolution and egg hatching", &myConfig->widescreenEvolution, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("During evolution and egg hatching, the backdrop and effects fill the view. The message box stays centered.\n"
            "Turn off for the 4:3 scene. Applies to the next scene.");
    }
    ConfigCheckBox("Widescreen battle menus", &myConfig->widescreenBattleMenus, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("In single-screen battles, keep the Pok\xC3\xA9" "mon and Bag menus centered and fill the sides with their background color.\n"
            "Turn off for the 4:3 menus. Applies the next time one opens.");
    }
    ConfigCheckBox("Single-screen bag", &myConfig->gridBag, configChanged);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("On: with the single-screen layout, the bag shows its items as a grid of icons\n"
            "or a list with names (X/Y). Off: the classic bag. Applies the next time the bag opens.");
    }
    SettingsRow("Pok\xC3\xA9" "dex units", "Heights and weights in the Pok\xC3\xA9" "dex.");
    int pokedexUnits = myConfig->pokedexUnits;
    if (ImGui::Combo("##PokedexUnits", &pokedexUnits, "Metric\0Imperial\0")) {
        myConfig->pokedexUnits = static_cast<PokedexUnits>(pokedexUnits);
        configChanged = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Metric: 0.5 m, 6.2 kg. Imperial: 1'08\", 13.7 lbs.\n"
            "The INFO tab changes at once; other screens the next time they open.");
    }
    ImGui::EndTable();

    if (configChanged) {
        SIM_Config_prj_SaveConfigFile(myConfig);
    }
}

void GraphicsContents()
{
    SIM_Config_prj_type *myConfig = SIM_Config_prj_GetConfig();
    bool configChanged = false;

    ImGui::SeparatorText("Battle arenas");
    if (BeginSettings("BattleArenaSettings")) {
        ConfigCheckBox("BW2 Arena Upgrade", &myConfig->hdBattleArenas, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Use upgraded scenery and platforms. Turn off for the original BW2 arenas.");
        ImGui::BeginDisabled(!myConfig->hdBattleArenas);
        SettingsRow("Arena resolution", "Only the environment changes. Sprites and menus keep their usual resolution.");
        static const int heights[] = { 270, 360, 540 };
        int preset = myConfig->arenaHeight == 270 ? 0 : myConfig->arenaHeight == 540 ? 2 : 1;
        if (ImGui::Combo("##ArenaResolution", &preset, "Pixel 270p\0Pixel 360p\0Pixel 540p\0")) {
            myConfig->arenaHeight = heights[preset];
            configChanged = true;
        }
        ConfigCheckBox("Arena reflections", &myConfig->arenaReflections, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Water and polished floors mirror the Pok\xc3\xa9mon and trainers standing on them.");
        ImGui::EndDisabled();
        ConfigCheckBox("Battle sprite lighting", &myConfig->battleSpriteLighting, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Pok\xc3\xa9mon and trainers take some of the arena's light at night, dawn and dusk (BW2 battle visuals).");
        ImGui::EndTable();
    }
    if (!myConfig->bw2BattleVisuals)
        ImGui::TextDisabled("Requires BW2 battle visuals in General.");

    ImGui::SeparatorText("Visual effects");
    if (BeginSettings("GraphicsSettings")) {
        ConfigCheckBox("Richer day/night lighting", &myConfig->enhancedDayNight, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Also adds golden sunsets, longer evening shadows and moonlit forests to upgraded BW2 arenas.");
        ConfigCheckBox("Regional atmosphere", &myConfig->regionalAtmosphere, configChanged);
        // Keep the edge-smoothing control hidden for now. Antialias3D remains available in the INI.
        // ConfigCheckBox("Smooth 3D edges", &myConfig->antialias3D, configChanged);
        // if (myConfig->antialias3D) {
        //     int samples = SIM_Get3DAntialiasingSamples();
        //     if (samples) ImGui::TextDisabled("3D edges: %dx MSAA + downsampling", samples);
        //     else ImGui::TextDisabled("3D edges: high-resolution downsampling");
        // }
        ConfigCheckBox("Correct model lighting", &myConfig->correctLighting, configChanged);
        ConfigCheckBox("Environmental details", &myConfig->environmentalParticles, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Also adds leaves, pollen, fireflies, dust and embers to upgraded BW2 arenas.");
        ConfigCheckBox("Soft character shadows", &myConfig->softContactShadows, configChanged);
        ConfigCheckBox("Character cast shadows", &myConfig->castShadows, configChanged);
        ConfigCheckBox("Water shimmer and ripples", &myConfig->waterEffects, configChanged);
        ConfigCheckBox("Weather effects", &myConfig->weatherEffects, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Adds wind-driven rain, wet ground, low mist, snow, blizzards, volcanic ash, sandstorms and sunlight through the forest canopy.");
        ConfigCheckBox("Coherent night lighting", &myConfig->nightLighting, configChanged);
        ConfigCheckBox("Night window and lamp glow", &myConfig->nightGlows, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Also lights windows and street lamps in upgraded BW2 town arenas.");
        ConfigCheckBox("Emissive bloom", &myConfig->emissiveBloom, configChanged);
        ImGui::EndTable();
    }
    if (configChanged) SIM_Config_prj_SaveConfigFile(myConfig);
}

void GeneralContentsPrj()
{
    SIM_Config_prj_type *myConfig = SIM_Config_prj_GetConfig();
    bool configChanged = false;
    ImGui::SeparatorText("Black 2 / White 2 ROM features");
    bool ready = BwBattle_AssetsReady();
    if (BeginSettings("BattleVisuals")) {
        ImGui::BeginDisabled(!ready);
        ConfigCheckBox("BW2 battle visuals", &myConfig->bw2BattleVisuals, configChanged);
        ImGui::EndDisabled();
        const char *buttonLabel = ready ? "Re-extract BW2 ROM..." : "Select BW2 ROM...";
        const float buttonWidth = ImGui::CalcTextSize(buttonLabel).x + ImGui::GetStyle().FramePadding.x * 2;
        if (ImGui::GetContentRegionAvail().x >= ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x + buttonWidth)
            ImGui::SameLine();
        if (ImGui::Button(buttonLabel)) {
            OpenFileDialog([](std::string path) {
                auto result = BwBattle_ExtractAssets(path.c_str());
                FollowerAssets_Reload();
                BwMonSprites_Reload();
                sBw2ExtractMessage = BwBattle_ExtractResultMessage(result);
                if (result == BWBATTLE_EXTRACT_OK && BwBattle_AssetsReady()) {
                    auto *config = SIM_Config_prj_GetConfig();
                    if (!config->bw2BattleVisuals) {
                        config->bw2BattleVisuals = TRUE;
                        SIM_Config_prj_SaveConfigFile(config);
                    }
                }
            });
        }
        bool overworldReady = FollowerAssets_Ready();
        ImGui::BeginDisabled(!overworldReady);
        ConfigCheckBox("Overworld encounters", &myConfig->overworldEncounters, configChanged, overworldReady);
        ImGui::BeginDisabled(!myConfig->overworldEncounters);
        ConfigCheckBox("Living world", &myConfig->livingWorld, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Visible wild Pok\xC3\xA9" "mon sleep at night or by day, and timid ones run away. Some only come in one season or weather. Footprints lead to rare ones. Birds cross the sky. Walk to get close; running startles them.");
        ImGui::BeginDisabled(!myConfig->livingWorld);
        ConfigCheckBox("Wild Pokémon habits", &myConfig->wildHabits, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Watch Starly peck, Ponyta graze and Pachirisu dart back and forth. Habits depend on the species.");
        ConfigCheckBox("Species-specific behaviour", &myConfig->wildQuirks, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Adds quirks to wild habits and interactions. Watch Gastly fade, Pachirisu dart between trees and Buizel race swimmers along the bank.");
        ConfigCheckBox("Wild Pokémon interactions", &myConfig->wildInteractions, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Nearby wild Pokémon greet each other, play tag, spar and answer each other's calls.");
        ConfigCheckBox("Wild Pokémon weather reactions", &myConfig->wildWeather, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Watch Water types play in the rain and Electric types stir in thunderstorms. Others take cover by trees and cliffs until it clears.");
        ConfigCheckBox("Wild Pokémon foraging", &myConfig->wildForaging, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Some wild Pokémon search for fallen Berries or shake leaves from trees. You still get the full harvest.");
        ConfigCheckBox("Wild Pokémon chain reactions", &myConfig->wildChainReactions, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Nearby Pokémon investigate rustles, answer calls and pass on alarms. A splash or a playful hop can draw others in.");
        ConfigCheckBox("Wild Pokémon territories", &myConfig->wildTerritories, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Some species patrol a patch. With interactions on, they challenge nearby rivals. With chasing on, they warn you and turn back if you leave.");
        ConfigCheckBox("Wild Pokémon families", &myConfig->wildFamilies, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Evolved herd leaders wait for their young, call them closer and step in when a hunter or a passing trainer gets too close.");
        ConfigCheckBox("Wild Pokémon nesting", &myConfig->wildNesting, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Watch wild Pokémon gather twigs and grass, weave a nest and return to it. With families on, parents defend the young at home.");
        ImGui::BeginDisabled(!myConfig->wildNesting || !myConfig->wildFamilies || !myConfig->wildForaging || !myConfig->wildInteractions);
        ConfigCheckBox("Wild Pokémon feeding", &myConfig->wildFeeding, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Parents bring ripe Berries back to their young at the nest. You keep the full harvest. Requires nesting, families, foraging and interactions.");
        ImGui::EndDisabled();
        ConfigCheckBox("Wild Pokémon environmental play", &myConfig->wildEnvironmentalPlay, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Buizel splash in puddles, Ponyta roll in tall grass and Bug-type Pokémon climb nearby trees.");
        ConfigCheckBox("Wild Pokémon chase you", &myConfig->wildChase, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Aggressive Pok\xC3\xA9" "mon run at you from Route 203 on. You can outrun them. A Repel or a lead 10 levels stronger keeps them away.");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ConfigCheckBox("Pokémon follower", &myConfig->pokemonFollower, configChanged, overworldReady);
        ImGui::BeginDisabled(!myConfig->pokemonFollower);
        ConfigCheckBox("Follower interactions", &myConfig->followerWorld, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Stop to let your follower greet passing partners, investigate Berries, flowers and water, or nap. With Living world and overworld encounters, it also notices tracks and plays with wild Pokémon.");
        ImGui::EndDisabled();
        ConfigCheckBox("Surf / Rock Climb mounts", &myConfig->pokemonMounts, configChanged, overworldReady);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Ride the Pok\xC3\xA9" "mon itself when surfing and rock climbing instead of the original blob and rock.");
        ImGui::EndDisabled();
        ConfigCheckBox("Towns sleep at night", &myConfig->townNights, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Children go home in the evening, others later, and are back in the morning. Shops and anyone with something to give or to do stay.");
        ConfigCheckBox("Townspeople walk about", &myConfig->townRoutines, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Townspeople who only talk meet elsewhere in town in the mornings and evenings, and walk there and home.");
        ConfigCheckBox("Social interactions", &myConfig->socialInteractions, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Townspeople and travellers have their own habits. Watch for greetings, shared jokes and impromptu duets. Some prefer their own company.");
        ConfigCheckBox("Local scenes", &myConfig->localScenes, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Watch the morning rush in Jubilife, shift changes in Oreburgh and more. You can walk through these scenes. Pok\xC3\xA9" "mon need the BW2 sprites.");
        ImGui::BeginDisabled(!myConfig->localScenes);
        ConfigCheckBox("Vary local scenes daily", &myConfig->varyLocalScenes, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Different visitors and routines each day. Return on the same date to see the same cast.");
        ImGui::EndDisabled();
        ConfigCheckBox("Rare world events", &myConfig->rareWorldEvents, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Watch for rare gatherings and follow clues in the discovery journal. Get close to help a lost or stranded Pokémon.");
        DiscoveryJournal(overworldReady, myConfig->movingWeather);
        ConfigCheckBox("Travellers on the roads", &myConfig->travellers, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("People walk from town to town, more by day than by night. Some bring a Pok\xC3\xA9" "mon. Talk to them for news of rare ones.");
        ImGui::BeginDisabled(!myConfig->travellers);
        ConfigCheckBox("Traveller battles", &myConfig->travellerBattles, configChanged);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("About one traveller in three asks for a battle when you talk to them. You can say no. Their levels follow your party, their teams your Badges.");
        ImGui::EndDisabled();
        ConfigCheckBox("Moving weather", &myConfig->movingWeather, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Rain, snow, thunderstorms and fog drift across Sinnoh, by date and time. They count in battle, but not before the first Gym, and fog never does. The Pok\xC3\xA9" "tch gets a forecast.");
        bool monSpritesReady = BwMonSprites_Ready();
        ImGui::BeginDisabled(!monSpritesReady);
        ConfigCheckBox("BW sprites", &myConfig->bwMonSprites, configChanged, monSpritesReady);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Black 2 / White 2 art for the summary screen, the Pok\xC3\xA9" "dex and Pok\xC3\xA9" "mon icons. Applies to screens opened after changing it.");
        ImGui::EndTable();
    }
    if (!sBw2ExtractMessage.empty()) ImGui::TextWrapped("%s", sBw2ExtractMessage.c_str());
    if (!ready) ImGui::TextWrapped("BW2 graphics not extracted.");
    else if (!FollowerAssets_Ready())
        ImGui::TextWrapped("Re-extract your BW2 ROM to enable followers, mounts and overworld encounters.");
    else if (!BwMonSprites_Ready())
        ImGui::TextWrapped("Re-extract your BW2 ROM to enable BW sprites.");
    else if (!BwBattle_IrisAssetsReady() || !BwBattle_IrisVsReady())
        ImGui::TextWrapped("Re-extract your BW2 ROM to enable all Iris graphics.");


    if(configChanged) {
        SIM_Config_prj_SaveConfigFile(myConfig);
    }


}

void DeveloperContentsPrj()
{
    auto *myConfig = SIM_Config_prj_GetConfig();
    bool configChanged = false;
    ImGui::SeparatorText("Saving");
    if (BeginSettings("AutosaveSettings")) {
        ConfigCheckBox("Autosave", &myConfig->autosave, configChanged);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Archive progress every two minutes when overworld control is safe. Keeps the newest ten autosaves per slot.");
        ImGui::EndTable();
    }
    ImGui::SeparatorText("Frame rate");
    if (BeginSettings("FrameRateSettings")) {
        SettingsRow("Frame rate");
        int frameRate = myConfig->enable60fps ? 1 : 0;
        if (ImGui::Combo("##FrameRate", &frameRate, "30 FPS\0" "60 FPS\0")) {
            myConfig->enable60fps = frameRate == 1;
            configChanged = true;
        }
        ImGui::EndTable();
    }
    ImGui::SeparatorText("Game clock");
    GameClockContents();
    ImGui::SeparatorText("Overworld encounters");
    if (BeginSettings("OverworldEncounterSettings")) {
        SettingsRow("Overworld encounter count", "Maximum visible wild Pokemon at once. 0 stops new spawns; existing Pokemon remain until they leave.");
        if (ImGui::SliderInt("##OverworldEncounterCount", &myConfig->overworldEncounterCount,
                0, OVERWORLD_ENCOUNTER_CAPACITY, "%d", ImGuiSliderFlags_AlwaysClamp))
            configChanged = true;
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Ctrl+click to type an exact value.");
        ImGui::TextDisabled("Range: 0-%d", OVERWORLD_ENCOUNTER_CAPACITY);
        ImGui::EndTable();
    }
    ImGui::SeparatorText("Assertions");
    if (BeginSettings("Assertions")) {
        ConfigCheckBox("Enable GF_Asserts", &myConfig->enableAsserts, configChanged);
        ConfigCheckBox("Break debugger on assertion", &myConfig->breakDebuggerOnGfAssert, configChanged);
        ImGui::EndTable();
    }
    if (configChanged) SIM_Config_prj_SaveConfigFile(myConfig);
    ImGui::SeparatorText("Rendering diagnostics");
    if (ImGui::Button("Reload light table"))
        FieldLights_Reload();
    ImGui::TextWrapped("%s", FieldLights_Status());
    static bool emissionOnly;
    if (ImGui::Checkbox("Show emission only", &emissionOnly))
        FieldVisuals_SetEmissionDebug(emissionOnly);
    static bool frameTimings;
    if (ImGui::Checkbox("Measure frame timings", &frameTimings))
        SIM_SetRenderGpuProfiling(frameTimings);
    if (frameTimings) {
        ImGui::TextDisabled("CPU work: %.2f ms; total frame: %.2f ms", SIM_GetRenderFrameTime() / 1000000.0, SIM_GetFullFrameTime() / 1000000.0);
        float gpu = SIM_GetRenderGpuMs();
        if (gpu < 0) ImGui::TextDisabled("GPU: waiting for timing result");
        else ImGui::TextDisabled("GPU elapsed: %.2f ms (%d frames old)", gpu, SIM_GetRenderGpuSampleAge());
        ImGui::TextWrapped("Renderer: %s", SIM_GetGraphicsRenderer());
    }
    static bool waterTimings;
    ImGui::Checkbox("Measure water timings", &waterTimings);
    SIM_SetWaterProfiling(waterTimings);
    if (waterTimings)
        ImGui::TextDisabled("Water: %.3f ms CPU, %.3f ms GPU", FieldVisualEffects_GetWaterCpuMs(), FieldVisualEffects_GetWaterCount() ? SIM_GetWaterGpuMs() : 0);
    ImGui::TextDisabled("Night sources: %d", FieldVisualEffects_GetLightCount());
    FieldNightLighting night;
    FieldVisuals_NightLighting(FieldVisuals_GetTime(GetSecondsSinceMidnight()), &night);
    ImGui::TextDisabled("Sun %.2f, moon %.2f, emission %.2f", night.sunIntensity, night.moonIntensity, night.emissionActivation);
    ImGui::TextDisabled("Visible effects: %d particles, %d water tiles, %d ripples",
        FieldVisualEffects_GetParticleCount(), FieldVisualEffects_GetWaterCount(), FieldVisualEffects_GetRippleCount());

    ImGui::Separator();
    ImGui::Text("Lighting preview: %s", FieldVisuals_GetTimePreviewName());
    if (ImGui::Button("Cycle time of day")) {
        FieldVisuals_CycleTimePreview();
    }
    if (ImGui::Button("Use real time")) {
        FieldVisuals_ResetTimePreview();
    }
    ImGui::TextWrapped("Lighting only; resets on restart. Resume game logic if paused to see the preview.");

    ImGui::TextWrapped("Project build: %s", SIM_GetProjectGitHash());
}
}
