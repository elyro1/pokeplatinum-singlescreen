#ifndef SIM_CONFIG_PRJ_H
#define SIM_CONFIG_PRJ_H

#include <nitro/types.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BATTLE_PACING_SMOOTH,
    BATTLE_PACING_QUICK,
    BATTLE_PACING_TURBO,
    BATTLE_PACING_COUNT,
} BattlePacing;

typedef enum {
    PORT_SPEED_FAST,
    PORT_SPEED_FASTER,
    PORT_SPEED_INSTANT,
    PORT_SPEED_NORMAL,
    PORT_SPEED_COUNT,
} PortSpeed;

typedef enum {
    NICKNAME_MODE_ASK,
    NICKNAME_MODE_ALWAYS,
    NICKNAME_MODE_NEVER,
    NICKNAME_MODE_COUNT,
} NicknameMode;

typedef enum {
    POKEDEX_UNITS_METRIC,
    POKEDEX_UNITS_IMPERIAL,
    POKEDEX_UNITS_COUNT,
} PokedexUnits;

typedef enum {
    RUNNING_SHOES_HOLD, // Original: hold B to run.
    RUNNING_SHOES_AUTO_RUN, // HG/SS's shoes toggle switched on: run by default, hold B to walk.
    RUNNING_SHOES_COUNT,
} RunningShoesMode;

typedef struct {
    BOOL enable60fps; // Speed correction is automatic at 60 FPS.
    BattlePacing battlePacing;
    PortSpeed textSpeed; // Overrides the saved text setting, in and out of battle.
    PortSpeed battleBarSpeed; // HP/EXP progression, independent of effects and text.
    NicknameMode nicknameMode; // Automatic nickname offers; explicit renaming remains available.
    BOOL partyPokedex;
    BOOL widescreenPokedex; // Read when the Pokédex opens.
    BOOL widescreenPoketch; // Solid gray sides around the Pokétch.
    BOOL widescreenSummary; // Read when the Pokémon summary opens.
    BOOL widescreenEvolution; // The evolution scene across the whole view. Read when it starts.
    BOOL widescreenBattleMenus; // Extend the backgrounds of the battle's Pokémon and Bag menus.
    BOOL gridBag; // The bag's grid of item icons with the single-screen layout; off keeps the classic bag. Read when it opens.
    PokedexUnits pokedexUnits; // Heights and weights in the Pokédex.
    RunningShoesMode runningShoes;
    BOOL fastWildBattleIntro; // Shorten eligible BW2 wild battle intros.
    BOOL disableLowHPBeep; // Silences the low-HP warning in both battle presentations.
    BOOL improvedPoketch; // Adds the wild Pokemon Poketch app after the retail apps; never saved.
    BOOL bwMonSprites; // BW2's art for the summary screen, the Pokédex and the icons, when its assets are extracted
    BOOL bw2BattleVisuals; // Show battles with Black 2 / White 2's view when its assets are extracted (docs/bwbattle.md)
    BOOL overworldEncounters;
    BOOL livingWorld; // Visible wild Pokemon sleep, flee and chase.
    BOOL wildHabits;
    BOOL wildQuirks;
    BOOL wildInteractions;
    BOOL wildWeather;
    BOOL wildForaging;
    BOOL wildChainReactions;
    BOOL wildTerritories;
    BOOL wildFamilies;
    BOOL wildNesting;
    BOOL wildFeeding;
    BOOL wildEnvironmentalPlay;
    BOOL ambientWildlife;
    BOOL wildChase; // Aggressive ones chase the player; needs livingWorld.
    BOOL townNights; // Townspeople who only talk go home at night.
    BOOL socialInteractions; // Personalities, idle habits and spontaneous greetings.
    BOOL townRoutines; // They meet elsewhere in town in the mornings and evenings.
    BOOL localScenes; // Recurring sights specific to a town or route.
    BOOL rareWorldEvents; // Calendar sightings and the per-save discovery journal.
    BOOL varyLocalScenes; // Daily changes of cast and choreography.
    BOOL travellers; // People walk the roads between towns.
    BOOL travellerBattles; // Some of them ask for a battle.
    BOOL movingWeather; // Rain, snow, storms and fog drift across the region.
    int overworldEncounterCount; // Maximum visible wild Pokemon, 0-30.
    BOOL autosave; // Periodically archive progress separately from manual saves.
    BOOL pokemonFollower;
    BOOL followerWorld; // Ambient reactions while stopped.
    BOOL pokemonMounts; // Ride the party Pokemon when surfing and rock climbing, with the BW2 overworld sprites.
    BOOL enableAsserts; // Should asserts cause a communication error?
    BOOL breakDebuggerOnGfAssert; // When true, break the debugger when a GF_ASSERT fails
    BOOL enhancedDayNight;
    BOOL regionalAtmosphere;
    BOOL antialias3D;
    BOOL correctLighting;
    BOOL environmentalParticles;
    BOOL softContactShadows;
    BOOL castShadows;
    BOOL waterEffects;
    BOOL weatherEffects;
    BOOL nightLighting;
    BOOL nightGlows;
    BOOL emissiveBloom;
    int arenaHeight; // 270, 360 or 540 pixels
    BOOL hdBattleArenas; // BW2's battle arenas drawn for a large screen (port/battle_arena.c); needs bw2BattleVisuals
    BOOL arenaReflections; // An HD arena's water and polished floors mirror the sprites (BwArena_BeginMirror)
    BOOL battleSpriteLighting; // The sprites of a BW2 battle take the arena's light (BwArena_SpriteColor)

    // Cheats section
    BOOL walkThroughWalls; // When enabled, allows the player to walk through walls
    BOOL disableRandomEncounters; // When enabled, all random encounters are turned off
    BOOL runFromTrainerBattles; // When enabled, allows running away from trainer battles
} SIM_Config_prj_type;

void SIM_Config_prj_LoadDefaults(SIM_Config_prj_type * aConfig);
BOOL SIM_Config_prj_LoadConfigFile(SIM_Config_prj_type * aConfig);
void SIM_Config_prj_SaveConfigFile(SIM_Config_prj_type * aConfig);
// Lists every setting with where its value came from (--print-config)
void SIM_Config_prj_PrintEffective(FILE *out);
void SIM_Config_prj_init();
SIM_Config_prj_type * SIM_Config_prj_GetConfig();

#ifdef __cplusplus
}
#endif

#endif
