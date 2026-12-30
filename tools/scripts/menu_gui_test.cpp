// Exercise the real menu/SDL/ImGui code without loading a ROM or touching saves.
#include <simulator/sim.h>
#include <simulator/sim_gui.hpp>
#include <simulator/sim_layered_fs.h>
#include <simulator/sim_net.h>
#include <simulator/sim_audio.h>
#include <simulator/imgui/imgui.hpp>
#include <simulator/glad/glad.h>
#include "imgui_internal.h"
#include "gui_internal.hpp"
#include "texture_cache.hpp"
#include "port/gameplay/run_config.h"
#include "port/gameplay/spoiler_log.h"
#include "port/gameplay/world_seed.h"
#include "port/config/sim_config_prj.h"
#include "bwbattle/bwbattle.h"
#include "port/assets/follower_assets.h"
#include "port/visuals/bw_mon_sprites.h"
extern "C" {
#include "rtc.h"
}

#include <cassert>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <string>
#include <vector>

static SIM_config_type config;
static SDL_Window *window;
static SIM_Net_State_t netState = SIM_NET_STATE_DISCONNECTED;
static SIM_Net_Player_t players[SIM_NET_MAX_PLAYERS];
static bool manualBack;
static bool bw2Ready = true;
static RTCDate realDate = {26, 2, 28, RTC_WEEK_SATURDAY};
static RTCTime realTime = {23, 58, 30};
static std::vector<SIM::G3::TextureInfo> textures;
static int inspections;

SIM::G3::GraphicsStats SIM::G3::FinishFrame()
{
    return { 145, 2829, 97, 3, 2, 173, 4096, 985600, 152100 };
}

void SIM::G3::InspectTextures(std::vector<TextureInfo> &entries)
{
    ++inspections;
    entries = textures;
}

extern "C" {
bool BwBattle_AssetsReady() { return bw2Ready; }
bool BwBattle_IrisAssetsReady() { return bw2Ready; }
bool BwBattle_IrisVsReady() { return bw2Ready; }
BwBattleExtractResult BwBattle_ExtractAssets(const char *) { std::abort(); }
const char *BwBattle_ExtractResultMessage(BwBattleExtractResult) { std::abort(); }
int FollowerAssets_Ready() { return bw2Ready; }
void FollowerAssets_Reload() {}
int BwMonSprites_Ready() { return bw2Ready; }
void BwMonSprites_Reload() {}
SIM_config_type *SIM_GetConfigPtr() { return &config; }
SDL_Window *SIM_GetSDLWindow() { return window; }
u64 SIM_GetFullFrameTime() { return 16666666; }
u64 SIM_GetRenderFrameTime() { return 5000000; }
const char *SIM_GetGraphicsRenderer() { return "Menu test"; }
const char *SIM_GetLibntrGitHash() { return "test"; }
const char *SIM_GetProjectGitHash() { return "test"; }
void SIM_SetRenderGpuProfiling(BOOL) {}
float SIM_GetRenderGpuMs() { return 0; }
int SIM_GetRenderGpuSampleAge() { return 0; }
void SIM_SetWaterProfiling(BOOL) {}
float SIM_GetWaterGpuMs() { return 0; }
void SIM_SetInternalResolutionAfterRender(int scale) { config.internalResolutionScale = scale; }
void SIM_Audio_SetMasterVolume(int) {}
SIM_Net_State_t SIM_Net_GetCurrentState() { return netState; }
int SIM_Net_GetCurrentPlayerID() { return 0; }
int SIM_Net_GetPlayerCount() { return 0; }
const SIM_Net_Player_t *SIM_Net_GetPlayerList() { return players; }
BOOL SIM_Net_IsActive() { return netState != SIM_NET_STATE_UNINITIALIZED && netState != SIM_NET_STATE_DISCONNECTED; }
BOOL SIM_Net_InRoom() { return FALSE; }
const char *SIM_Net_GetError() { return nullptr; }
void SIM_Net_Stop() { netState = SIM_NET_STATE_DISCONNECTED; }
BOOL SIM_Net_StartHost() { netState = SIM_NET_STATE_HOST; return TRUE; }
BOOL SIM_Net_StartClient(char *) { netState = SIM_NET_STATE_CLIENT; return TRUE; }
BOOL SpoilerLog_Write(char *, size_t) { return FALSE; }
u64 OS_GetTick() { return 1; }
void ErrorHandling_AssertFail() { std::abort(); }
void RTC_Init() {}
RTCResult RTC_GetDateTimeAsync(RTCDate *date, RTCTime *time, RTCCallback callback, void *arg) {
    *date = realDate, *time = realTime;
    callback(RTC_RESULT_SUCCESS, arg);
    return RTC_RESULT_SUCCESS;
}
void FieldVisuals_ResetTimePreview() {}
struct TrainerInfo *SaveData_GetTrainerInfo(SaveData *) { return nullptr; }
u32 TrainerInfo_ID(const struct TrainerInfo *) { return 1; }
}
namespace SIM::GUI {
void GameplayContents();
void GeneralContentsPrj();
void HelpContents();
void GraphicsContents();
void BattleSpeedContents();
void GameClockContents();
void ProjectPage(Page page) {
    if (page == Page::General) GeneralContentsPrj();
    if (page == Page::Help) HelpContents();
    if (page == Page::Gameplay) GameplayContents();
    if (page == Page::Graphics) GraphicsContents();
    if (page == Page::SpeedText) BattleSpeedContents();
    if (page == Page::Developer) GameClockContents();
}
bool ProjectBack(Page) { if (!manualBack) return false; manualBack = false; return true; }
}

static bool Key(SDL_Keycode key, bool down = true, bool repeat = false) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.windowID = SDL_GetWindowID(window);
    e.key.keysym.sym = key;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(key);
    e.key.repeat = repeat;
    return SIM::GUI::ProcessEvent(&e);
}

static void Frame() {
    glClearColor(.035f, .045f, .065f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    SIM::GUI::NewFrame();
    SIM::GUI::Main();
    SIM::GUI::Render();
}

static void Capture(const char *name) {
    const char *directory = std::getenv("MENU_GUI_CAPTURE_DIR");
    if (!directory) return;
    int width, height;
    SDL_GL_GetDrawableSize(window, &width, &height);
    std::vector<unsigned char> pixels(width * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    const std::string path = std::string(directory) + "/" + name + ".ppm";
    FILE *file = std::fopen(path.c_str(), "wb");
    assert(file);
    std::fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (int y = height - 1; y >= 0; --y)
        assert(std::fwrite(pixels.data() + y * width * 3, 3, width, file) == (size_t)width);
    assert(std::fclose(file) == 0);
}

static ImGuiWindow *Panel() {
    return ImGui::FindWindowByName("Settings & tools###PCSettings");
}

static void CheckPanelFits() {
    auto *panel = Panel();
    assert(panel && panel->Active);
    auto *view = ImGui::GetMainViewport();
    assert(panel->Pos.x >= view->WorkPos.x - 1);
    assert(panel->Pos.y >= view->WorkPos.y - 1);
    assert(panel->Pos.x + panel->Size.x <= view->WorkPos.x + view->WorkSize.x + 1);
    assert(panel->Pos.y + panel->Size.y <= view->WorkPos.y + view->WorkSize.y + 1);
    // The footer must remain inside the root even when content scrolls.
    assert(panel->ScrollMax.y < 1);
    assert(panel->Scroll.y < 1);
}

static void Mouse(float x, float y, bool down) {
    SDL_Event motion{};
    motion.type = SDL_MOUSEMOTION;
    motion.motion.windowID = SDL_GetWindowID(window);
    motion.motion.x = (int)x;
    motion.motion.y = (int)y;
    SIM::GUI::ProcessEvent(&motion);
    SDL_Event e{};
    e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.windowID = SDL_GetWindowID(window);
    e.button.button = SDL_BUTTON_LEFT;
    e.button.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.button.x = (int)x;
    e.button.y = (int)y;
    SDL_WarpMouseInWindow(window, (int)x, (int)y);
    SIM::GUI::ProcessEvent(&e);
    Frame();
}

static bool PreviewShows(GLuint texture) {
    for (auto *window : ImGui::GetCurrentContext()->Windows) {
        if (!window->Active || std::string(window->Name).find("/Preview_") == std::string::npos) continue;
        for (const auto &cmd : window->DrawList->CmdBuffer)
            if (cmd.ElemCount && cmd.GetTexID() == texture) return true;
    }
    return false;
}

static void CheckTextureViewer() {
    using namespace SIM::GUI;
    Capture("developer-1024");
    assert(!inspections);
    Mouse(320, 300, true); Mouse(320, 300, false); Frame();
    assert(inspections && ImGui::FindWindowByName("3D texture cache")->Active);
    Capture("cache-empty");
    GLuint names[2];
    glGenTextures(2, names);
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_2D, names[i]);
        const unsigned char pixels[][4] = {
            { 32, 180, 170, 255 }, { 0, 0, 0, 0 }, { 90, 155, 230, 255 }, { 245, 180, 60, 255 },
        };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    }
    for (u64 n = 1; n <= 120; ++n)
        textures.push_back({n, n, n << 32, names[n % 2], 64, n % 2 ? 32u : 64u, n % 2 ? 1u : 3u, 2048, 32});
    Frame(); Frame();
    Capture("cache-1024");
    assert(PreviewShows(names[0]));
    Mouse(220, 180, true); Mouse(220, 180, false); Frame();
    assert(PreviewShows(names[1]));
    textures.erase(textures.end() - 2);
    Frame();
    assert(PreviewShows(names[0]));
    // Select A3I5. The previous PLTT16 selection must no longer appear in the preview.
    Mouse(140, 88, true); Mouse(140, 88, false); Frame();
    Key(SDLK_DOWN); Frame(); Key(SDLK_DOWN, false); Frame();
    Key(SDLK_RETURN); Frame(); Key(SDLK_RETURN, false); Frame();
    assert(PreviewShows(names[1]));
    config.menuScalePercent = 200;
    Frame(); Frame();
    Capture("cache-compact");
    config.menuScalePercent = 100;
    textures.clear();
    glDeleteTextures(2, names);
    Frame();
    assert(glGetError() == GL_NO_ERROR);
    const int visits = inspections;
    assert(Key(SDLK_ESCAPE));
    Key(SDLK_ESCAPE, false); Frame(); Frame();
    assert(inspections == visits && IsEnabled() && Panel()->Active);
}

static ImGuiWindow *CurrentPage() {
    for (auto *candidate : ImGui::GetCurrentContext()->Windows)
        if (candidate->Active && candidate->ParentWindow == Panel() &&
            std::string(candidate->Name).find("/Page_") != std::string::npos)
            return candidate;
    std::abort();
}

static void StartKeyboardCapture() {
    // Search the visible first binding row, using the actual child geometry.
    // The test tolerates changes in padding/font metrics.
    auto *page = CurrentPage();
    const float x = page->Pos.x + page->Size.x * .8f;
    const float end = page->Pos.y + std::min(page->Size.y - 20, 230.0f);
    for (float y = page->Pos.y + 65; y < end && !SIM::GUI::AppPadIsCapturing(); y += 10) {
        Mouse(x, y, true);
        Mouse(x, y, false);
    }
    assert(SIM::GUI::AppPadIsCapturing());
}

static void CheckBarSpeedControl() {
    auto *page = CurrentPage();
    auto *table = ImGui::GetCurrentContext()->Tables.GetByKey(page->GetID("BattleSpeed"));
    assert(table && table->ColumnsCount == 2);
    // Find the HP/EXP combo by hovering down the value column, so added rows don't move the target.
    const ImGuiID barSpeedId = ImHashStr("##BarSpeed", 0, table->ID);
    const float x = table->Columns[1].WorkMinX + 20;
    float y = page->Pos.y;
    for (; y < page->Pos.y + page->Size.y; y += 4) {
        Mouse(x, y, false);
        if (ImGui::GetCurrentContext()->HoveredId == barSpeedId)
            break;
    }
    assert(ImGui::GetCurrentContext()->HoveredId == barSpeedId);
    Mouse(x, y, true); Mouse(x, y, false);
    Key(SDLK_DOWN); Frame(); Key(SDLK_DOWN, false); Frame();
    Key(SDLK_DOWN); Frame(); Key(SDLK_DOWN, false); Frame();
    Key(SDLK_RETURN); Frame(); Key(SDLK_RETURN, false); Frame();
    auto *projectConfig = SIM_Config_prj_GetConfig();
    assert(projectConfig->battleBarSpeed == PORT_SPEED_NORMAL);
    assert(projectConfig->textSpeed == PORT_SPEED_FAST);
    assert(projectConfig->battlePacing == BATTLE_PACING_SMOOTH);
    // Selection automatically persists without changing the other speed controls.
    SIM_Config_prj_LoadDefaults(projectConfig);
    assert(SIM_Config_prj_LoadConfigFile(projectConfig));
    assert(projectConfig->battleBarSpeed == PORT_SPEED_NORMAL);
    assert(projectConfig->textSpeed == PORT_SPEED_FAST);
    assert(projectConfig->battlePacing == BATTLE_PACING_SMOOTH);
    assert(!projectConfig->disableLowHPBeep);
    projectConfig->disableLowHPBeep = TRUE;
    SIM_Config_prj_SaveConfigFile(projectConfig);
    SIM_Config_prj_LoadDefaults(projectConfig);
    assert(SIM_Config_prj_LoadConfigFile(projectConfig) && projectConfig->disableLowHPBeep);
    projectConfig->disableLowHPBeep = FALSE;
    assert(projectConfig->improvedPoketch);
    projectConfig->improvedPoketch = FALSE;
    SIM_Config_prj_SaveConfigFile(projectConfig);
    SIM_Config_prj_LoadDefaults(projectConfig);
    assert(SIM_Config_prj_LoadConfigFile(projectConfig) && !projectConfig->improvedPoketch);
    projectConfig->improvedPoketch = TRUE;
    SIM_Config_prj_SaveConfigFile(projectConfig);
}

static void Activate(ImGuiID id) {
    ImGui::ActivateItemByID(id);
    Frame(); Frame();
}

static void CheckGeneralAndHelp() {
    using namespace SIM::GUI;
    SelectPage(Page::General);
    Frame(); Frame();
    auto *page = CurrentPage();
    Capture("general");
    assert(page->ScrollMax.y < 1);
    Activate(ImHashStr("##Slot2", 0, page->GetID("GeneralSettings")));
    assert(ImGui::GetCurrentContext()->OpenPopupStack.Size == 1);
    Frame();
    Capture("gba-slot");
    Key(SDLK_ESCAPE); Frame(); Key(SDLK_ESCAPE, false); Frame();
    const auto action = [page](const char *label) {
        Activate(ImHashStr(label, 0, page->GetID("BattleVisuals")));
    };
    auto *settings = SIM_Config_prj_GetConfig();
    settings->pokemonFollower = FALSE;
    settings->overworldEncounters = TRUE;
    settings->bw2BattleVisuals = TRUE;
    action("Disable all");
    assert(!settings->livingWorld && !settings->wildFeeding && !settings->rareWorldEvents && !settings->bwMonSprites);
    assert(settings->overworldEncounters && !settings->pokemonFollower && settings->bw2BattleVisuals);
    SIM_Config_prj_LoadDefaults(settings);
    assert(SIM_Config_prj_LoadConfigFile(settings));
    assert(!settings->movingWeather && !settings->pokemonMounts && !settings->followerWorld);
    bw2Ready = false;
    Frame(); Frame();
    action("Enable all");
    assert(settings->movingWeather && settings->travellerBattles && settings->rareWorldEvents);
    assert(!settings->bwMonSprites && !settings->wildFeeding && !settings->pokemonMounts);
    Capture("general-no-bw2");
    bw2Ready = true;
    Frame(); Frame();
    action("Enable all");
    assert(settings->livingWorld && settings->wildFeeding && settings->bwMonSprites && settings->followerWorld);
    assert(settings->overworldEncounters && !settings->pokemonFollower && settings->bw2BattleVisuals);
    action("Customize...");
    auto &popups = ImGui::GetCurrentContext()->OpenPopupStack;
    assert(popups.Size == 1);
    Frame();
    Capture("more-features");
    auto *popup = popups[0].Window;
    auto *options = popup->DC.ChildWindows[0];
    Activate(options->GetID("Living world"));
    assert(!settings->livingWorld);
    Activate(options->GetID("Wild Pokémon habits"));
    assert(settings->wildHabits); // The disabled child keeps its preference.
    Activate(popup->GetID("Enable all"));
    assert(settings->livingWorld);
    Activate(popup->GetID("Done"));
    assert(popups.empty());

    SelectPage(Page::Help);
    Frame(); Frame();
    page = CurrentPage();
    Capture("help");
    Activate(ImHashStr("###ViewJournal", 0, page->GetID("Journal")));
    assert(popups.Size == 1);
    Frame();
    Capture("journal");
    config.menuScalePercent = 200;
    Frame(); Frame();
    Capture("journal-compact");
    config.menuScalePercent = 100;
    Frame(); Frame();
    Key(SDLK_ESCAPE); Frame(); Key(SDLK_ESCAPE, false); Frame();
    assert(popups.empty() && IsEnabled());
    Activate(page->GetID("Hidden legendaries"));
    assert(page->StateStorage.GetInt(page->GetID("Hidden legendaries")));
    Capture("help-legendaries");
    SDL_SetWindowSize(window, 1024, 576);
    Frame(); Frame();
}

static bool ClockIs(int year, int month, int day, int hour, int minute, int second) {
    for (int i = 0; i < 12; i++) UpdateRTC(); // It reads the clock every eleventh frame.
    RTCDate date;
    RTCTime time;
    GetCurrentDateTime(&date, &time);
    return date.year == year && (int)date.month == month && (int)date.day == day && (int)time.hour == hour && (int)time.minute == minute && (int)time.second == second;
}

static void CheckGameClock() {
    using namespace SIM::GUI;
    SelectPage(Page::Developer);
    Frame(); Frame();
    auto *page = CurrentPage();
    const auto step = [&](const char *row, int field, const char *button) {
        const ImGuiID fields = page->GetID(row);
        Activate(ImHashStr(button, 0, ImHashStr("##Value", 0, ImHashData(&field, sizeof(field), fields))));
    };
    ImGui::SetScrollY(page, page->ScrollMax.y);
    Frame(); Frame();
    Capture("game-clock");
    assert(GameClock_IsReal() && ClockIs(26, 2, 28, 23, 58, 30));
    // The fields start at the current time. Nothing changes before "Set clock".
    step("Date", 1, "+");
    step("Date", 2, "+"); step("Date", 2, "+"); step("Date", 2, "+");
    step("Time", 0, "-");
    assert(GameClock_IsReal() && ClockIs(26, 2, 28, 23, 58, 30));
    Activate(page->GetID("Set clock"));
    assert(!GameClock_IsReal() && ClockIs(26, 3, 31, 22, 58, 30));
    // It runs on, over midnight of the real clock too.
    realDate = {26, 3, 1, RTC_WEEK_SUNDAY}, realTime = {0, 0, 0};
    assert(ClockIs(26, 3, 31, 23, 0, 0));
    // February has no 31st.
    step("Date", 1, "-");
    Activate(page->GetID("Set clock"));
    assert(ClockIs(26, 2, 28, 22, 58, 30));
    Activate(page->GetID("Stop the clock"));
    realTime.hour = 5;
    assert(GameClock_IsStopped() && ClockIs(26, 2, 28, 22, 58, 30));
    Activate(page->GetID("Set clock"));
    assert(GameClock_IsStopped());
    Activate(page->GetID("Stop the clock"));
    assert(!GameClock_IsStopped() && ClockIs(26, 2, 28, 22, 58, 30));
    realTime.minute = 2;
    assert(ClockIs(26, 2, 28, 23, 0, 30));
    Activate(page->GetID("Use real clock"));
    assert(GameClock_IsReal() && ClockIs(26, 3, 1, 5, 2, 0));
    // Stopping works from the real clock as well.
    Activate(page->GetID("Stop the clock"));
    realTime.minute = 9;
    assert(ClockIs(26, 3, 1, 5, 2, 0));
    Activate(page->GetID("Use real clock"));
    assert(ClockIs(26, 3, 1, 5, 9, 0));
    ImGui::SetScrollY(page, 0);
    Frame(); Frame();
}

// Clicks a Gameplay page checkbox, scrolling to it first. FALSE when the mouse never reaches it.
static bool ClickGameplayOption(const char *group, const char *name) {
    ImGuiWindow *list = nullptr;
    for (auto *candidate : ImGui::GetCurrentContext()->Windows)
        if (candidate->Active && std::string(candidate->Name).find("/GameplayOptions_") != std::string::npos)
            list = candidate;
    assert(list);
    for (float scroll = 0;; scroll += list->Size.y * .5f) {
        ImGui::SetScrollY(list, std::min(scroll, list->ScrollMax.y));
        Frame(); Frame();
        auto *table = ImGui::GetCurrentContext()->Tables.GetByKey(list->GetID(group));
        if (table) {
            const ImGuiID id = ImHashStr("##Value", 0, ImHashStr(name, 0, table->ID));
            const float x = table->Columns[table->ColumnsCount - 1].WorkMinX + 8;
            for (float y = list->InnerClipRect.Min.y; y < list->InnerClipRect.Max.y; y += 4) {
                Mouse(x, y, false);
                if (ImGui::GetCurrentContext()->HoveredId == id) {
                    Mouse(x, y, true); Mouse(x, y, false);
                    return true;
                }
            }
        }
        if (scroll >= list->ScrollMax.y) return false;
    }
}

static void CheckGameplayPage() {
    using namespace SIM::GUI;
    SelectPage(Page::Gameplay);
    RunConfig_EndSession();
    Frame(); Frame();
    Capture("gameplay-no-save");
    GameplayConfig before = *GameplayConfig_Get();
    ClickGameplayOption("Moves & tutors", "infiniteTMs");
    assert(GameplayConfig_Get()->infiniteTMs == before.infiniteTMs);

    // A loaded save: edits apply at once, to the rules its run file is written from.
    assert(!RunConfig_LoadForSave("gui-save.bin"));
    Frame(); Frame();
    Capture("gameplay-save");
    assert(ClickGameplayOption("Moves & tutors", "infiniteTMs"));
    assert(!GameplayConfig_Get()->infiniteTMs && !RunConfig_Get()->gameplay.infiniteTMs);
    assert(ClickGameplayOption("Moves & tutors", "infiniteTMs"));
    assert(GameplayConfig_Get()->infiniteTMs);
    // The randomizers stay as chosen at New Game.
    ClickGameplayOption("Encounters & events", "randomizedWildEncounters");
    assert(!RunConfig_Get()->gameplay.randomizedWildEncounters);
    Capture("gameplay-randomizer");
    ClickGameplayOption("Encounters & events", "randomizedStarters");
    ClickGameplayOption("Battle rules", "shuffledGymLeaders");
    ClickGameplayOption("Battle rules", "randomizedTrainers");
    assert(!RunConfig_Get()->gameplay.randomizedStarters && !RunConfig_Get()->gameplay.shuffledGymLeaders
        && !RunConfig_Get()->gameplay.randomizedTrainers);

    // A run from a world code keeps the rules the code set; the rest stays open.
    WorldCode world;
    WorldCode_ForDate(2026, 12, 22, &world);
    RunConfig run;
    RunConfig_Init(&run, GameplayConfig_Get());
    WorldCode_ApplyToRun(&world, &run);
    RunConfig_Begin(&run, "gui-world.bin");
    Frame(); Frame();
    Capture("gameplay-world");
    assert(ClickGameplayOption("Encounters & events", "missingWildSpecies"));
    assert(!GameplayConfig_Get()->missingWildSpecies);
    RunConfig_Get()->gameplay.missingWildSpecies = TRUE;
    RunConfig_Get()->sharedWorld = TRUE;
    Frame(); Frame();
    ClickGameplayOption("Encounters & events", "missingWildSpecies");
    assert(GameplayConfig_Get()->missingWildSpecies);
    Capture("gameplay-world-shared");
    assert(ClickGameplayOption("Moves & tutors", "infiniteTMs"));
    assert(!GameplayConfig_Get()->infiniteTMs);

    // An unreadable run file locks the whole page.
    std::ofstream("gui-broken.bin.run.ini") << "[Gameplay]\nbroken\n";
    RunConfig_LoadForSave("gui-broken.bin");
    assert(RunConfig_IsReadOnly());
    Frame(); Frame();
    Capture("gameplay-unreadable");
    ClickGameplayOption("Moves & tutors", "infiniteTMs");
    assert(GameplayConfig_Get()->infiniteTMs);
    RunConfig_EndSession();
}

int main() {
    using namespace SIM::GUI;
    InitRTC();
    GameplayConfig_Init();
    SIM_Config_prj_LoadDefaults(SIM_Config_prj_GetConfig());
    SIM_Config_LoadDefaults(&config);
    assert(config.menuScalePercent == 0 && !config.pauseWhileMenuOpen);
    // Old configs inherit readable-menu defaults.
    std::ofstream("sim_config.ini") << "[General]\nMasterVolume=72\n";
    SIM_Config_LoadConfigFile(&config);
    assert(config.masterVolume == 72 && config.menuScalePercent == 0 && !config.pauseWhileMenuOpen);
    assert(config.padSettings.swapScreensKey == SDLK_PLUS);
    for (const char *bad : {"-1", "99", "101", "174", "201", "nan", "150oops", "99999999999999999999999"}) {
        std::ofstream("sim_config.ini") << "[Interface]\nMenuScalePercent=" << bad << '\n';
        SIM_Config_LoadConfigFile(&config);
        assert(config.menuScalePercent == 0);
    }
    config.menuScalePercent = 175;
    config.padSettings.swapScreensKey = SDLK_F6;
    config.pauseWhileMenuOpen = FALSE;
    SIM_Config_SaveConfigFile(&config);
    SIM_Config_LoadDefaults(&config);
    SIM_Config_LoadConfigFile(&config);
    assert(config.menuScalePercent == 175 && !config.pauseWhileMenuOpen);
    assert(config.padSettings.swapScreensKey == SDLK_F6);
    config.pauseWhileMenuOpen = TRUE;
    SIM_Config_SaveConfigFile(&config);
    SIM_Config_LoadDefaults(&config);
    SIM_Config_LoadConfigFile(&config);
    assert(config.pauseWhileMenuOpen);
    config.menuScalePercent = 100;
    config.pauseWhileMenuOpen = FALSE;

    assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) == 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    window = SDL_CreateWindow("Menu regression", 0, 0, 1024, 768, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    assert(window);
    SDL_GLContext gl = SDL_GL_CreateContext(window);
    assert(gl);
    assert(gladLoadGLLoader(SDL_GL_GetProcAddress));
    Init(window, gl);
    assert(ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard);
    assert(!IsEnabled() && !IsGameLogicPaused());
    config.padSettings.guiKey = SDLK_UNKNOWN;
    assert(!Key(SDLK_TAB) && !IsEnabled());
    assert(Key(SDLK_F1) && IsEnabled());
    assert(Key(SDLK_F1, true, true) && IsEnabled());
    Key(SDLK_F1, false);
    assert(Key(SDLK_F1) && !IsEnabled());
    Key(SDLK_F1, false);
    config.padSettings.guiKey = SDLK_TAB;
    assert(Key(SDLK_TAB) && IsEnabled() && !IsGameLogicPaused());
    config.pauseWhileMenuOpen = TRUE;
    assert(IsGameLogicPaused());
    assert(ConsumeInputReset() && !ConsumeInputReset());
    assert(Key(SDLK_TAB, true, true) && IsEnabled()); // Holding TAB must not flicker.
    Key(SDLK_TAB, false);
    Frame(); Frame();

    CheckGeneralAndHelp();
    std::filesystem::create_directories("mods/Autumn");
    std::filesystem::create_directories("mods/Alternate icons");
    SelectPage(Page::Mods);
    Frame(); Frame();
    Capture("mods-1024");
    CheckPanelFits();
    assert(!config.layeredFS);
    Mouse(275, 138, true); Mouse(275, 138, false);
    assert(config.layeredFS);
    // Disable Alternate icons, then move it below Autumn.
    Mouse(275, 350, true); Mouse(275, 350, false);
    Mouse(940, 350, true); Mouse(940, 350, false);
    auto mods = SIM::LayeredFS::Discover();
    assert(mods.size() == 2 && mods[0].name == "Autumn" && mods[0].enabled);
    assert(mods[1].name == "Alternate icons" && !mods[1].enabled);

    SelectPage(Page::SpeedText);
    Frame(); Frame();
    Capture("battle-speed-1024");
    CheckBarSpeedControl();
    CheckGameClock();
    SelectPage(Page::SpeedText);
    Frame(); Frame();

    // Both pause modes and an active connection still isolate gameplay input.
    assert(Key(SDLK_z) && Key(SDLK_z, false));
    config.pauseWhileMenuOpen = FALSE;
    assert(!IsGameLogicPaused() && Key(SDLK_RIGHT));
    Key(SDLK_RIGHT, false);
    config.pauseWhileMenuOpen = TRUE;
    netState = SIM_NET_STATE_CLIENT;
    assert(!IsGameLogicPaused());
    netState = SIM_NET_STATE_DISCONNECTED;
    assert(IsGameLogicPaused());

    // The explicit Developer pause is independent of automatic menu pause.
    config.pauseWhileMenuOpen = FALSE;
    SelectPage(Page::Developer);
    Frame(); Frame();
    CheckTextureViewer();
    assert(!config.graphicsStats);
    Mouse(275, 345, true); Mouse(275, 345, false); Frame();
    assert(config.graphicsStats);
    Toggle(); Frame(); Frame();
    auto *stats = ImGui::FindWindowByName("Graphics statistics");
    assert(stats && stats->Active && (stats->Flags & ImGuiWindowFlags_NoMouseInputs));
    Capture("graphics-stats");
    config.menuScalePercent = 200;
    Frame(); Frame();
    assert(stats->Pos.x + stats->Size.x <= ImGui::GetMainViewport()->Size.x);
    config.menuScalePercent = 100;
    Enable(); Frame(); Frame();
    assert(!stats->Active);
    Mouse(275, 345, true); Mouse(275, 345, false); Frame();
    assert(!config.graphicsStats);
    Mouse(275, 242, true); Mouse(275, 242, false); Frame(); Frame();
    assert(IsGameLogicPaused());
    Toggle();
    assert(!IsEnabled() && IsGameLogicPaused());
    Enable(); Frame(); Frame();
    Mouse(275, 242, true); Mouse(275, 242, false); Frame(); Frame();
    assert(!IsGameLogicPaused());
    config.pauseWhileMenuOpen = TRUE;

    SelectPage(Page::Controls);
    Frame(); Frame();
    auto click = [](int x, int y) {
        Mouse(x, y, false); Frame();
        Mouse(x, y, true); Mouse(x, y, false); Frame(); Frame();
    };
    click(415, 165);
    Capture("controller");
    click(275, 203);
    Capture("touch");
    assert(config.padSettings.touchCursor);
    click(735, 332);
    assert(AppPadIsCapturing());
    SDL_Event bind{};
    bind.type = SDL_JOYBUTTONDOWN;
    bind.jbutton.button = 11;
    assert(ProcessEvent(&bind) && AppPadIsCapturing()); // Axis capture ignores buttons.
    bind.type = SDL_JOYAXISMOTION;
    bind.jaxis.axis = 4;
    bind.jaxis.value = -22000;
    assert(ProcessEvent(&bind) && !AppPadIsCapturing());
    assert(config.padSettings.touchRightAxis == (SIM_CONFIG_JOY_AXIS_MINUS_MASK | 4));
    Frame(); Frame();
    click(907, 332);
    assert(config.padSettings.touchRightAxis == SIM_CONFIG_JOY_INVALID_KEY);
    click(735, 287);
    bind.type = SDL_JOYBUTTONDOWN;
    bind.jbutton.button = 12;
    assert(ProcessEvent(&bind) && config.padSettings.touchJoyKey == 12);
    Frame(); Frame();
    click(294, 165);
    const int sizes[][2] = {{1024,576}, {1280,800}, {1920,1080}, {3840,2160}};
    for (const auto &size : sizes) {
        SDL_SetWindowSize(window, size[0], size[1]);
        for (int scale : {0,100,125,150,175,200}) {
            config.menuScalePercent = scale;
            for (int page = 0; page < static_cast<int>(Page::Count); ++page) {
                SelectPage(static_cast<Page>(page));
                Frame(); Frame();
                CheckPanelFits();
            }
        }
    }
    config.menuScalePercent = 100;
    SDL_SetWindowSize(window, 1024,576);
    CheckGameplayPage();
    SelectPage(Page::Controls);
    Frame(); Frame();
    const int oldA = config.padSettings.aKey;
    StartKeyboardCapture();
    assert(Key(SDLK_F1));
    assert(IsEnabled() && !AppPadIsCapturing() && config.padSettings.aKey == oldA);
    Key(SDLK_F1, false);
    StartKeyboardCapture();
    assert(Key(SDLK_ESCAPE));
    assert(IsEnabled() && !AppPadIsCapturing() && config.padSettings.aKey == oldA);
    Key(SDLK_ESCAPE, false);
    StartKeyboardCapture();
    assert(Key(SDLK_TAB)); // Binding capture owns TAB before the menu shortcut.
    assert(IsEnabled() && !AppPadIsCapturing());
    assert(config.padSettings.aKey == SDLK_TAB);
    Key(SDLK_TAB, false);

    manualBack = true;
    assert(Key(SDLK_ESCAPE) && IsEnabled() && !manualBack);
    Key(SDLK_ESCAPE, false);
    assert(Key(SDLK_ESCAPE) && !IsEnabled() && !IsGameLogicPaused());
    Key(SDLK_ESCAPE, false);
    assert(ConsumeInputReset());

    // A key held in the menu is blocked until release after closing.
    Enable();
    Key(SDLK_z);
    Toggle();
    assert(Key(SDLK_z, true, true));
    assert(Key(SDLK_z, false));
    assert(!Key(SDLK_z));
    Key(SDLK_z, false);
    // Platform events must still reach the application.
    Enable();
    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    assert(!ProcessEvent(&event));
    event.type = SDL_QUIT;
    assert(!ProcessEvent(&event));
    std::puts("Menu GUI: config migration, scaling/layout, graphics overlay, touch bindings, pause and input ownership passed.");
}
