// Opt-in Linux test bridge. The controller owns progression; this file only
// observes state, supplies normal input, and installs isolated test fixtures.
#define _POSIX_C_SOURCE 200809L
#include <nitro.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The game's precompiled header includes libc before this translation unit's
// POSIX feature macro; declare these two POSIX interfaces explicitly here.
extern FILE *fdopen(int fd, const char *mode);
extern int fileno(FILE *stream);

#include "constants/battle/condition.h"
#include "constants/charcode.h"
#include "constants/field/dynamic_map_features.h"
#include "constants/heap.h"
#include "generated/badges.h"
#include "generated/game_records.h"
#include "generated/items.h"
#include "generated/trainers.h"

#include "battle/battle_context.h"
#include "battle/battle_lib.h"
#include "battle/battle_system.h"
#include "bwbattle/bw_adapter.h"
#include "bwbattle/bwbattle.h"
#include "field/field_system.h"
#include "field/field_system_sub2_t.h"
#include "port/visuals/field_birds.h"
#include "port/visuals/field_wildlife.h"
#include "port/visuals/local_scenes.h"
#include "overlay006/wild_encounters.h"
#include "overlay008/gym_features.h"
#include "overlay009/ov9_02249960.h"
#include "port/config/sim_config_prj.h"
#include "port/debug/autoplay_test.h"
#include "port/debug/debug_field.h"
#include "map_header_data.h"
#include "port/gameplay/follower_world.h"
#include "port/gameplay/gameplay_config.h"
#include "port/gameplay/nuzlocke.h"
#include "port/gameplay/run_config.h"
#include "port/gameplay/travellers.h"
#include "port/gameplay/people_social.h"
#include "port/gameplay/wild_foraging.h"
#include "port/gameplay/wild_scenes.h"
#include "port/gameplay/wild_tracks.h"
#include "port/gameplay/wild_visitors.h"
#include "port/gameplay/world_seed.h"
#include "savedata/save_table.h"

#include "overlay005/daycare.h"

#include "bag.h"
#include "dynamic_map_features.h"
#include "encounter.h"
#include "field_battle_data_transfer.h"
#include "field_map_change.h"
#include "field_overworld_state.h"
#include "field_task.h"
#include "game_options.h"
#include "game_records.h"
#include "heap.h"
#include "map_header.h"
#include "map_matrix.h"
#include "map_object.h"
#include "berry_patch_graphics.h"
#include "berry_patch_manager.h"
#include "overworld_encounters.h"
#include "party.h"
#include "pc_boxes.h"
#include "persisted_map_features.h"
#include "overlay005/dynamic_terrain_height.h"
#include "overlay005/land_data.h"
#include "player_avatar.h"
#include "pokedex.h"
#include "pokemon.h"
#include "save_player.h"
#include "savedata_misc.h"
#include "system_flags.h"
#include "system_data.h"
#include "terrain_collision_manager.h"
#include "trainer_info.h"
#include "tv_segment.h"
#include "unk_0205B33C.h"
#include "vars_flags.h"

extern void SIM_Autopilot_RequestShot(const char *path);

static FILE *sRead, *sWrite;
static unsigned sFrame, sMenuFrame, sBattleFrame;
static int sEnabled = -1, sTouchX = -1, sTouchY = -1, sFixture;
// Pad 0x1000 hands the frame to the player's own keys and touch (route recording)
#define PASS_THROUGH_PAD 0x1000
static u32 sPhysicalPad;
static int sPassThrough;
static char sText[1024], sMenu[4096], sBattle[4096];
static unsigned sTextSerial;
static long long sApp;
static int sAppState;
static int sBattles, sLosses;
static int sLastResult, sMarshSpecies;
static BOOL sBwAssets;
static unsigned sUIFrame;
static char sUI[256], sWatch[256];
static unsigned sWatchFrame;
static char sPartyOrder[64];
static unsigned sPartyOrderFrame;

void AutoplayTest_PartyOrder(const u8 *slots)
{
    if (sEnabled != 1) {
        return;
    }
    sPartyOrderFrame = sFrame;
    snprintf(sPartyOrder, sizeof(sPartyOrder), "[%u,%u,%u,%u,%u,%u]", slots[0], slots[1], slots[2], slots[3], slots[4], slots[5]);
}

// The app and the enclosing Pokétch menu update on the same frame.
void AutoplayTest_Watch(const char *name, int state, int cursor, int detail)
{
    if (sEnabled != 1) {
        return;
    }
    sWatchFrame = sFrame;
    snprintf(sWatch, sizeof(sWatch), "{\"name\":\"%s\",\"state\":%d,\"cursor\":%d,\"detail\":%d}", name, state, cursor, detail);
}

void AutoplayTest_UI(const char *name, int state, int cursor, int detail)
{
    if (sEnabled != 1) {
        return;
    }
    sUIFrame = sFrame;
    snprintf(sUI, sizeof(sUI), "{\"name\":\"%s\",\"state\":%d,\"cursor\":%d,\"detail\":%d}", name, state, cursor, detail);
}

void AutoplayTest_Result(int result, int battleType)
{
    if (sEnabled != 1 || (battleType & BATTLE_TYPE_CATCH_TUTORIAL)) {
        return;
    }
    sBattles++;
    sLastResult = result;
    if (result == BATTLE_RESULT_LOSE || result == BATTLE_RESULT_DRAW) {
        sLosses++;
    }
}

void AutoplayTest_App(const ApplicationManager *app)
{
    if (sEnabled != 1) {
        return;
    }
    sApp = (long long)(uintptr_t)app->template.main - (long long)(uintptr_t)AutoplayTest_ReadPad;
    sAppState = app->procState;
}

static void Fail(const char *reason)
{
    fprintf(stderr, "[story-test] %s\n", reason);
    exit(2);
}

static void Decode(const String *text, char *out, size_t capacity)
{
    size_t n = 0;
    if (text != NULL && text != STRING_LIST_TERMINATOR) {
        for (unsigned i = 0; i < text->size && n + 1 < capacity; i++) {
            u16 c = text->data[i];
            char a = ' ';
            if (c >= CHAR_A && c <= CHAR_Z) {
                a = 'A' + c - CHAR_A;
            } else if (c >= CHAR_a && c <= CHAR_z) {
                a = 'a' + c - CHAR_a;
            } else if (c >= CHAR_0 && c <= CHAR_9) {
                a = '0' + c - CHAR_0;
            } else if (c == CHAR_EXCLAMATION) {
                a = '!';
            } else if (c == CHAR_QUESTION) {
                a = '?';
            } else if (c == CHAR_COMMA) {
                a = ',';
            } else if (c == CHAR_PERIOD) {
                a = '.';
            } else if (c == CHAR_EOS) {
                break;
            }
            // Whitespace also safely replaces format codes and punctuation.
            if (a != ' ' || n == 0 || out[n - 1] != ' ') {
                out[n++] = a;
            }
        }
    }
    out[n] = 0;
}

void AutoplayTest_Text(const String *text)
{
    if (sEnabled != 1) {
        return;
    }
    char decoded[1024];
    Decode(text, decoded, sizeof(decoded));
    // Keep save and battle prompts with short names while excluding HUD labels.
    if ((strlen(decoded) >= 20 || strstr(decoded, " saved the game.") || strncmp(decoded, "What will ", 10) == 0)
        && strcmp(decoded, sText) != 0) {
        strcpy(sText, decoded);
        sTextSerial++;
    }
}

void AutoplayTest_Menu(int kind, int cursor, int count, const StringList *choices)
{
    if (sEnabled != 1) {
        return;
    }
    sMenuFrame = sFrame;
    int n = snprintf(sMenu, sizeof(sMenu), "{\"kind\":%d,\"cursor\":%d,\"choices\":[", kind, cursor);
    for (int i = 0; i < count && i < 16; i++) {
        char label[128];
        Decode(choices[i].entry, label, sizeof(label));
        n += snprintf(sMenu + n, sizeof(sMenu) - n, "%s\"%s\"", i ? "," : "", label);
    }
    snprintf(sMenu + n, sizeof(sMenu) - n, "]}");
}

void AutoplayTest_Battle(BattleSubscreen *subscreen)
{
    if (sEnabled != 1) {
        return;
    }
    sBattleFrame = sFrame;
    BattleSystem *sys = subscreen->battleSys;
    BattleContext *ctx = BattleSystem_GetBattleContext(sys);
    int attacker = BattleSystem_GetBattlerOfType(sys, subscreen->battlerType);
    int defender = attacker ^ 1;
    for (int i = 0; i < BattleSystem_GetMaxBattlers(sys); i++) {
        if (BattleSystem_GetBattlerSide(sys, i) != BattleSystem_GetBattlerSide(sys, attacker)
            && ctx->battleMons[i].curHP > 0) {
            defender = i;
            break;
        }
    }
    BattleMon *a = &ctx->battleMons[attacker], *d = &ctx->battleMons[defender];
    u8 invalid = BattleSystem_CheckInvalidMoves(sys, ctx, attacker, 0, CHECK_INVALID_ALL);
    int n = snprintf(sBattle, sizeof(sBattle), "{\"menu\":%d,\"cursor\":[%d,%d,%d],\"type\":%u,\"invalid\":%u,"
                                               "\"attacker\":[%u,%d,%u,%u,%u,%u],\"defender\":[%u,%d,%u,%u,%u,%u],\"moves\":[",
        subscreen->activeMenuConfigIndex,
        subscreen->cursor.x,
        subscreen->cursor.y,
        subscreen->cursor.isActive,
        BattleSystem_GetBattleType(sys),
        invalid,
        a->level,
        a->curHP,
        a->attack,
        a->spAttack,
        a->type1,
        a->type2,
        d->species,
        d->curHP,
        d->defense,
        d->spDefense,
        d->type1,
        d->type2);
    for (int i = 0; i < 4; i++) {
        const MoveTable *move = &ctx->aiContext.moveTable[a->moves[i]];
        u32 flags = 0;
        // This helper reads battle state and writes only its output mask; it
        // does not sample RNG or alter the combatants.
        BattleSystem_CalcEffectiveness(ctx, a->moves[i], 0, a->ability, d->ability, Battler_HeldItemEffect(ctx, defender), d->type1, d->type2, &flags);
        n += snprintf(sBattle + n, sizeof(sBattle) - n, "%s[%u,%u,%u,%u,%u,%u,%u]", i ? "," : "", a->moves[i], a->ppCur[i], move->power, move->type, move->class, move->accuracy, !!(flags & MOVE_STATUS_INEFFECTIVE));
    }
    u8 byType[6] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    BattleSystem_SetBattlersByType(sys, byType);
    int targetSlot = -1;
    for (int i = 0; i < MAX_BATTLERS; i++) {
        if (byType[2 + i] == defender) {
            targetSlot = i;
        }
    }
    // The field Bag still includes items spent during this battle.
    Bag *bag = BattleSystem_GetBag(sys);
    int restores = bag ? Pocket_GetItemQuantity(bag->medicine, MEDICINE_POCKET_SIZE, ITEM_FULL_RESTORE, HEAP_ID_BATTLE) : 0;
    snprintf(sBattle + n, sizeof(sBattle) - n, "],\"target_slot\":%d,\"active_species\":%u,"
        "\"active_status\":%u,\"confused\":%d,\"full_restores\":%d,\"battler\":%d,\"battlers\":%d,\"bw2\":%d,\"caught\":%d}",
        targetSlot, a->species, a->status, !!(a->statusVolatile & VOLATILE_CONDITION_CONFUSION),
        restores, attacker, BattleSystem_GetMaxBattlers(sys), BwAdapter_IsDrawing(),
        d->species && BattleSystem_HasCaughtSpecies(sys, d->species));
}

static void InstallFixture(FieldSystem *field)
{
    if (sFixture || field == NULL || !field->runningFieldMap) {
        Fail("fixture requested outside initial starter setup");
    }
    Party *party = SaveData_GetParty(field->saveData);
    if (!SaveData_IsNewGameData(field->saveData) || Party_GetCurrentCount(party) != 1
        || TrainerInfo_HasBadge(SaveData_GetTrainerInfo(field->saveData), 0)) {
        Fail("fixture requires one starter and no Coal Badge");
    }
    const int species[] = { SPECIES_MEW, SPECIES_BIBAREL, SPECIES_TROPIUS };
    const int moves[3][4] = {
        { MOVE_PSYCHIC, MOVE_AURA_SPHERE, MOVE_FLAMETHROWER, MOVE_THUNDERBOLT },
        { MOVE_SURF, MOVE_WATERFALL, MOVE_ROCK_CLIMB, MOVE_ROCK_SMASH },
        { MOVE_CUT, MOVE_FLY, MOVE_STRENGTH, MOVE_DEFOG }
    };
    TrainerInfo *trainer = SaveData_GetTrainerInfo(field->saveData);
    Party_Init(party);
    for (int i = 0; i < 3; i++) {
        Pokemon mon;
        // Fixed personality/IVs, and the current player's OT for obedience.
        Pokemon_InitWith(&mon, species[i], i == 0 ? 100 : 20, 31, TRUE, 0, OTID_SET, TrainerInfo_ID(trainer));
        Pokemon_SetValue(&mon, MON_DATA_OT_NAME, TrainerInfo_Name(trainer));
        u8 gender = TrainerInfo_Gender(trainer);
        Pokemon_SetValue(&mon, MON_DATA_OT_GENDER, &gender);
        for (int j = 0; j < 4; j++) {
            Pokemon_ResetMoveSlot(&mon, moves[i][j], j);
        }
        Party_AddPokemon(party, &mon);
    }
    sFixture = 1;
    fprintf(stderr, "[story-test] installed Mew/Bibarel/Tropius fixture\n");
}

// What the link activities ask for before they start
static void InstallLinkSupplies(FieldSystem *field)
{
    const BagItem supplies[] = { { ITEM_POFFIN_CASE, 1 }, { ITEM_CHERI_BERRY, 20 }, { ITEM_ORAN_BERRY, 20 } };

    if (!field || !field->runningFieldMap || !getenv("PLATINUM_LINK_FUZZ")) {
        Fail("link supplies require a disposable link run");
    }

    Bag *bag = SaveData_GetBag(field->saveData);

    for (int i = 0; i < NELEMS(supplies); i++) {
        if (Bag_GetItemQuantity(bag, supplies[i].item, HEAP_ID_FIELD2) == 0) {
            Bag_TryAddItem(bag, supplies[i].item, supplies[i].quantity, HEAP_ID_FIELD2);
        }
    }
}

static void InstallTradeFixture(FieldSystem *field, int fixture)
{
    if (sFixture || !field || !field->runningFieldMap || FieldSystem_IsRunningTask(field)
        || field->location->mapHeaderID != MAP_HEADER_JUBILIFE_CITY_POKECENTER_2F || !getenv("PLATINUM_TRADE_TRIAL")) {
        Fail("trade fixture requires a disposable Union Room trial");
    }
    Party *party = SaveData_GetParty(field->saveData);
    TrainerInfo *trainer = SaveData_GetTrainerInfo(field->saveData);
    Party_Init(party);
    for (int i = 0; i < 2; i++) {
        Pokemon mon;
        int species = i ? SPECIES_BIBAREL : (fixture == 6 ? SPECIES_KADABRA : SPECIES_STARLY);
        Pokemon_InitWith(&mon, species, 20, 31, TRUE, 100 * fixture + i, OTID_SET, TrainerInfo_ID(trainer));
        Pokemon_SetValue(&mon, MON_DATA_OT_NAME, TrainerInfo_Name(trainer));
        Party_AddPokemon(party, &mon);
    }
    if (strcmp(getenv("PLATINUM_TRADE_TRIAL"), "egg") == 0) { // For a Spin Trade
        Pokemon egg;
        Egg_CreateEgg(&egg, fixture == 6 ? SPECIES_HAPPINY : SPECIES_RIOLU, 1, trainer, 3, 2);
        Party_AddPokemon(party, &egg);
    }
    sFixture = fixture;
}

// Disposable interaction run only. The runner restores the menus checkpoint afterwards.
static void InstallInteractionFixture(FieldSystem *field)
{
    if (sFixture || field == NULL || !field->runningFieldMap || FieldSystem_IsRunningTask(field)
        || field->location->mapHeaderID != MAP_HEADER_HEARTHOME_CITY || !getenv("PLATINUM_INTERACTION_TRIAL")) {
        Fail("interaction fixture requires an isolated Hearthome trial");
    }

    Party *party = SaveData_GetParty(field->saveData);
    TrainerInfo *trainer = SaveData_GetTrainerInfo(field->saveData);
    Bag *bag = SaveData_GetBag(field->saveData);
    if (Party_GetCurrentCount(party) < 3) {
        Fail("interaction fixture needs a reserve for the Potion test");
    }
    // Two level-ups give one cancellation and one completed evolution.
    Pokemon *lead = Party_GetPokemonBySlotIndex(party, 0);
    Pokemon_InitWith(lead, SPECIES_ABRA, 15, 31, TRUE, 12345, OTID_SET, TrainerInfo_ID(trainer));
    const u16 moves[] = { MOVE_TELEPORT, MOVE_SHADOW_BALL, MOVE_REST, MOVE_REFLECT };
    for (int i = 0; i < 4; i++) {
        Pokemon_ResetMoveSlot(lead, moves[i], i);
    }

    TrainerInfo_SetMoney(trainer, 0);
    Bag_Init(bag);
    const BagItem supplies[] = {
        { ITEM_TOWN_MAP, 1 }, { ITEM_POTION, 1 }, { ITEM_ANTIDOTE, 1 },
        { ITEM_TM17, 1 }, { ITEM_RARE_CANDY, 2 }
    };
    for (int i = 0; i < NELEMS(supplies); i++) {
        if (!Bag_TryAddItem(bag, supplies[i].item, supplies[i].quantity, HEAP_ID_FIELD2)) {
            Fail("could not prepare interaction supplies");
        }
    }
    sFixture = 2;
}

static BOOL FieldTask_InteractionDouble(FieldTask *task)
{
    int *state = FieldTask_GetState(task);
    if (*state != 0) {
        return TRUE;
    }
    (*state)++;
    Encounter_NewVsTrainer(task, TRAINER_TWINS_LIV_AND_LIZ, TRAINER_TWINS_LIV_AND_LIZ, 0, HEAP_ID_FIELD2, NULL);
    return FALSE;
}

static void StartInteractionEncounter(FieldSystem *field, int fixture)
{
    if (sFixture != 2 || !DEBUG_CanUseFieldTools()
        || field->location->mapHeaderID != (fixture == 5 ? MAP_HEADER_GREAT_MARSH_5 : MAP_HEADER_HEARTHOME_CITY)) {
        Fail("battle fixture outside disposable interaction trial");
    }
    if (fixture == 3) {
        // A reserve's HP is unaffected by enemy attacks during the item turn.
        if (!GameplayConfig_Get()->prohibitBattleItems) {
            Pokemon *reserve = Party_GetPokemonBySlotIndex(SaveData_GetParty(field->saveData), 2);
            u16 hp = Pokemon_GetValue(reserve, MON_DATA_MAX_HP, NULL);
            if (hp <= 20 || Pokemon_GetValue(reserve, MON_DATA_IS_EGG, NULL)) {
                Fail("expected a healthy reserve for the Potion test");
            }
            hp -= 20;
            Pokemon_SetValue(reserve, MON_DATA_HP, &hp);
            if (!Bag_TryAddItem(SaveData_GetBag(field->saveData), ITEM_POTION, 1, HEAP_ID_FIELD2)) {
                Fail("could not supply a battle Potion");
            }
        }
        sBwAssets = BwBattle_AssetsReady();
        FieldSystem_CreateTask(field, FieldTask_InteractionDouble, NULL);
        return;
    }

    FieldOverworldState *overworld = SaveData_GetFieldOverworldState(field->saveData);
    u16 *balls = FieldOverworldState_GetSafariBallCount(overworld);
    if (fixture == 4) {
        TVBroadcast_ResetSafariGameData(SaveData_GetTVBroadcast(field->saveData));
        *balls = 30;
        *FieldOverworldState_GetSafariStepCount(overworld) = 0;
        FieldTask_StartMapChangeFly(field, MAP_HEADER_GREAT_MARSH_5, -1, 62, 107, DIR_SOUTH);
        return;
    }

    if (!sMarshSpecies) {
        // A fly transition clears the Safari flag. Start the session after arrival.
        SystemFlag_SetSafariGameActive(SaveData_GetVarsFlags(field->saveData));
        // Keep the same target across escapes and the repeat registration check.
        const u16 candidates[] = { SPECIES_WOOPER, SPECIES_BIDOOF, SPECIES_MAGIKARP, SPECIES_HOOTHOOT, SPECIES_BUDEW };
        for (int i = 0; i < NELEMS(candidates); i++) {
            if (!Pokedex_HasCaughtSpecies(SaveData_GetPokedex(field->saveData), candidates[i])) {
                sMarshSpecies = candidates[i];
                break;
            }
        }
        if (!sMarshSpecies) {
            Fail("no unregistered Marsh species available");
        }
    }
    if (!*balls || !SystemFlag_CheckSafariGameActive(SaveData_GetVarsFlags(field->saveData))) {
        Fail("Safari game is not active");
    }
    FieldBattleDTO *dto = FieldBattleDTO_NewSafari(HEAP_ID_FIELD2, *balls);
    FieldBattleDTO_Init(dto, field);
    CreateWildMon_Scripted(field, sMarshSpecies, 20, dto);
    Encounter_NewVsWild(field, dto);
}

// Pastoria gym: the pressed button sets the water plate's height, which
// decides the tiles a player can step between. Movement is simulated for each
// of the three heights (the PastoriaGymPressedButton order) so the controller
// can plan button presses. Emitted on entry, after each water change and when
// the player enters another quarter block, since only loaded blocks have
// terrain: their tiles are 'x'.
static int sPastoriaWater = -1, sPastoriaQuarter = -1;

static void PastoriaGymSnapshot(FieldSystem *f, int playerX, int playerZ)
{
    static const fx32 waterHeights[] = { 0, MAP_OBJECT_TILE_SIZE * 2, MAP_OBJECT_TILE_SIZE * 4 };
    PersistedMapFeatures *features = MiscSaveBlock_GetPersistedMapFeatures(f->saveData);

    if (PersistedMapFeatures_GetID(features) != DYNAMIC_MAP_FEATURES_PASTORIA_GYM) {
        return;
    }

    const PastoriaGymPersistedFeature *gym = PersistedMapFeatures_GetBuffer(features, DYNAMIC_MAP_FEATURES_PASTORIA_GYM);
    int water = gym->pressedButton;
    fprintf(sWrite, ",\"pastoria_water\":%d", water);

    int quarter = playerX / (MAP_TILES_COUNT_X / 2) | playerZ / (MAP_TILES_COUNT_Z / 2) << 8;
    if ((water == sPastoriaWater && quarter == sPastoriaQuarter) || FieldSystem_IsRunningTask(f)) {
        return;
    }
    sPastoriaWater = water;
    sPastoriaQuarter = quarter;

    int width = MapMatrix_GetWidth(f->mapMatrix) * MAP_TILES_COUNT_X;
    int height = MapMatrix_GetHeight(f->mapMatrix) * MAP_TILES_COUNT_Z;
    fx32 current = DynamicTerrainHeightManager_GetHeight(0, f->dynamicTerrainHeightMan);
    static const int steps[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };

    // Per level, one hex digit per tile: bit n blocks the step in direction n
    // (up, down, left, right), as tools/autoplay's DIRECTIONS.
    fprintf(sWrite, ",\"gym_size\":[%d,%d],\"gym_moves\":[", width, height);
    for (int level = 0; level < 3; level++) {
        DynamicTerrainHeightManager_SetHeight(0, waterHeights[level], f->dynamicTerrainHeightMan);
        fprintf(sWrite, "%s\"", level ? "," : "");
        for (int tileZ = 0; tileZ < height; tileZ++) {
            for (int tileX = 0; tileX < width; tileX++) {
                VecFx32 pos = {
                    tileX * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2,
                    0,
                    tileZ * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2,
                };
                u16 attr = 0xffff;
                f->terrainCollisionMan->getTileAttributes(f, tileX, tileZ, &attr);
                if (attr == 0xffff) {
                    fprintf(sWrite, "x");
                    continue;
                }
                u8 source;
                pos.y = TerrainCollisionManager_GetHeight(f, waterHeights[level], pos.x, pos.z, &source);
                int blocked = 0;
                for (int dir = 0; dir < 4; dir++) {
                    int nextX = tileX + steps[dir][0], nextZ = tileZ + steps[dir][1];
                    if (nextX < 0 || nextZ < 0 || nextX >= width || nextZ >= height
                        || TerrainCollisionManager_WillPlayerCollide(f, &pos, nextX, nextZ, NULL)) {
                        blocked |= 1 << dir;
                    }
                }
                fprintf(sWrite, "%x", blocked);
            }
        }
        fprintf(sWrite, "\"");
    }
    fprintf(sWrite, "]");
    DynamicTerrainHeightManager_SetHeight(0, current, f->dynamicTerrainHeightMan);
}

// Read persisted state only. Probing movement can switch the active platform.
static void DistWorldSnapshot(FieldSystem *f)
{
    PersistedMapFeatures *features = MiscSaveBlock_GetPersistedMapFeatures(f->saveData);
    if (PersistedMapFeatures_GetID(features) != DYNAMIC_MAP_FEATURES_DISTORTION_WORLD
        || f->unk_04 == NULL || f->unk_04->dynamicMapFeaturesData == NULL) {
        return;
    }
    const DistWorldPersistedData *data = PersistedMapFeatures_GetBuffer(features, DYNAMIC_MAP_FEATURES_DISTORTION_WORLD);
    enum AvatarDistortionState state = PlayerAvatar_MapDistortionState(f->playerAvatar);
    fprintf(sWrite, ",\"dist_world\":{\"state\":%d,\"ghost\":%u,\"platform\":%u,\"moving\":%u,\"boulders\":%u}",
        state, data->hiddenGhostPropGroups, data->currentFloatingPlatformIndex, data->movingPlatformFlags, data->boulderPuzzleFlags);
}

// Indoor maps with height layers (caves): flood-fill the places a walking
// player can reach from the current tile and height, with the player's own
// height and collision checks. A tile can be crossed on more than one layer
// (a passage under a ledge), so the result is a graph of (tile, layer): for
// each, [x, z, height in map units, blocked directions (bit n = up, down,
// left, right), the layer each open step lands on]. Steps into blocks that
// aren't loaded yet are neither blocked nor followed (layer -1). Emitted when
// the map, the player's height layer or quarter block changes.
static void WalkMovesSnapshot(FieldSystem *f, int playerX, int playerZ)
{
    enum { MAX_SIZE = 128, LAYERS = 4 };
    static int lastMap = -1, lastLayer = -1, lastQuarter = -1;
    static u8 count[MAX_SIZE * MAX_SIZE];
    static fx32 heights[MAX_SIZE * MAX_SIZE][LAYERS];
    static u32 queue[MAX_SIZE * MAX_SIZE * LAYERS];
    static const int steps[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
    if (f->mapMatrix == NULL || f->landDataMan == NULL || f->terrainCollisionMan == NULL) {
        return;
    }
    int width = MapMatrix_GetWidth(f->mapMatrix) * MAP_TILES_COUNT_X;
    int height = MapMatrix_GetHeight(f->mapMatrix) * MAP_TILES_COUNT_Z;
    fx32 playerHeight = PlayerAvatar_GetPos(f->playerAvatar)->y;
    int playerLayer = playerHeight / MAP_OBJECT_TILE_SIZE;
    int quarter = playerX / (MAP_TILES_COUNT_X / 2) | playerZ / (MAP_TILES_COUNT_Z / 2) << 8;

    if (MapHeader_GetMapMatrixID(f->location->mapHeaderID) == 0 || width > MAX_SIZE || height > MAX_SIZE
        || playerX < 0 || playerZ < 0 || playerX >= width || playerZ >= height || FieldSystem_IsRunningTask(f)
        || (lastMap == f->location->mapHeaderID && lastLayer == playerLayer && lastQuarter == quarter)) {
        return;
    }
    lastMap = f->location->mapHeaderID;
    lastLayer = playerLayer;
    lastQuarter = quarter;

    memset(count, 0, sizeof(count));
    int head = 0, tail = 0;
    int start = playerX + playerZ * width;
    heights[start][0] = playerHeight;
    count[start] = 1;
    queue[tail++] = start;
    fprintf(sWrite, ",\"walk_graph\":[");
    while (head < tail) {
        int index = queue[head] % (MAX_SIZE * MAX_SIZE), layer = queue[head] / (MAX_SIZE * MAX_SIZE);
        head++;
        int tileX = index % width, tileZ = index / width;
        VecFx32 pos = { tileX * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2, heights[index][layer], tileZ * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2 };
        int blocked = 0, lands[4] = { -1, -1, -1, -1 };
        for (int dir = 0; dir < 4; dir++) {
            int nextX = tileX + steps[dir][0], nextZ = tileZ + steps[dir][1];
            u16 attr = 0xffff;
            if (nextX < 0 || nextZ < 0 || nextX >= width || nextZ >= height) {
                blocked |= 1 << dir;
                continue;
            }
            f->terrainCollisionMan->getTileAttributes(f, nextX, nextZ, &attr);
            if (attr == 0xffff || !LandDataManager_CanEnterTile(f->landDataMan, nextX, nextZ)) {
                continue;
            }
            if (TerrainCollisionManager_WillPlayerCollide(f, &pos, nextX, nextZ, NULL)) {
                blocked |= 1 << dir;
                continue;
            }
            int next = nextX + nextZ * width;
            u8 source;
            fx32 nextHeight = TerrainCollisionManager_GetHeight(f, pos.y, nextX * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2, nextZ * MAP_OBJECT_TILE_SIZE + MAP_OBJECT_TILE_SIZE / 2, &source);
            for (int i = 0; i < count[next] && lands[dir] < 0; i++) {
                fx32 diff = heights[next][i] - nextHeight;
                if (diff < 4 * FX32_ONE && diff > -4 * FX32_ONE) {
                    lands[dir] = i;
                }
            }
            if (lands[dir] < 0 && count[next] < LAYERS) {
                lands[dir] = count[next];
                heights[next][count[next]] = nextHeight;
                queue[tail++] = next + count[next] * (MAX_SIZE * MAX_SIZE);
                count[next]++;
            }
        }
        fprintf(sWrite, "%s[%d,%d,%d,%d,%d,%d,%d,%d]", head == 1 ? "" : ",", tileX, tileZ, (int)(pos.y / FX32_ONE), blocked,
            lands[0], lands[1], lands[2], lands[3]);
    }
    fprintf(sWrite, "]");
}

static void Snapshot(void)
{
    FieldSystem *f = DEBUG_GetFieldSystem();
    fprintf(sWrite, "{\"protocol\":1,\"frame\":%u,\"app\":%lld,\"app_state\":%d,\"fixture\":%d,\"battles\":%d,\"losses\":%d,\"text_id\":%u,\"text\":\"%s\",\"menu\":%s,\"battle\":%s", sFrame, sApp, sAppState, sFixture, sBattles, sLosses, sTextSerial, sText, sMenuFrame + 1 >= sFrame && sMenu[0] ? sMenu : "null", sBattleFrame + 1 >= sFrame && sBattle[0] ? sBattle : "null");
    // Live heaps as [id, size, free bytes], for scene.py's state dumps
    fprintf(sWrite, ",\"heaps\":[");
    for (u32 id = 0, first = 1, size, freeBytes; id < HEAP_ID_MAX; id++) {
        if (Heap_GetUsage(id, &size, &freeBytes)) {
            fprintf(sWrite, "%s[%u,%u,%u]", first ? "" : ",", id, size, freeBytes);
            first = 0;
        }
    }
    fprintf(sWrite, "]");
    fprintf(sWrite, ",\"watch\":%s", sWatchFrame + 1 >= sFrame && sWatch[0] ? sWatch : "null");
    fprintf(sWrite, ",\"pad\":%u", sPhysicalPad);
    // Also before the field exists, for the new-game setup screen
    fprintf(sWrite, ",\"ui\":%s", sUIFrame + 1 >= sFrame && sUI[0] ? sUI : "null");
    LinkFuzz_Snapshot(sWrite);
    if (f != NULL && f->saveData != NULL) {
        fprintf(sWrite, ",\"battle_order\":%s", sPartyOrderFrame + 1 >= sFrame && sPartyOrder[0] ? sPartyOrder : "null");
        fprintf(sWrite, ",\"last_result\":%d,\"battle_items_prohibited\":%d", sLastResult, GameplayConfig_Get()->prohibitBattleItems);
        // The save's run file (port/gameplay/run_config.h) and the Nuzlocke state of the current area
        if (RunConfig_IsActive()) {
            const NuzlockeRun *run = &RunConfig_Get()->nuzlocke;
            u16 species;
            enum RunAreaState areaState = Nuzlocke_CurrentAreaState(&species);
            WorldCode world;
            char code[WORLD_CODE_LENGTH + 1];
            WorldCode_FromRun(RunConfig_Get(), &world);
            WorldCode_Format(&world, code);
            fprintf(sWrite, ",\"run\":{\"seed\":%u,\"generator\":%u,\"code\":\"%s\",\"shared\":%d,\"nuzlocke\":%d,\"dupes\":%d,\"failed\":%d,\"balls\":%d,\"area\":%u,\"area_state\":%d,\"area_species\":%u,\"dead\":%u,\"ineligible\":%u,\"balls_blocked\":%d,\"wild_randomizer\":%d,\"exp_cap\":%d}",
                world.seed, world.version, code, RunConfig_Get()->sharedWorld, run->enabled, run->dupes, run->failed, run->ballsObtained, Nuzlocke_CurrentArea(), areaState, species,
                NuzlockeRun_CountDead(run, RUN_DEAD_FAINTED), NuzlockeRun_CountDead(run, RUN_DEAD_INELIGIBLE), Nuzlocke_BallsBlocked(),
                GameplayConfig_Get()->randomizedWildEncounters, GameplayConfig_Get()->expCap);
        } else {
            fprintf(sWrite, ",\"run\":null");
        }
        fprintf(sWrite, ",\"roamers\":[");
        for (int i = 0; i < RUN_ROAMER_COUNT; i++) {
            const RunRoamer *roamer = &RunConfig_Get()->roamers[i];
            fprintf(sWrite, "%s[%d,%u,%u]", i ? "," : "", roamer->state, roamer->routeIndex, roamer->roamer.currentHP);
        }
        fprintf(sWrite, "]");
        Bag *bag = SaveData_GetBag(f->saveData);
        fprintf(sWrite, ",\"registered\":%u,\"option_frame\":%d", Bag_GetRegisteredItem(bag), Options_Frame(SaveData_GetOptions(f->saveData)));
        if (sFixture == 2) {
            Pokemon *lead = Party_GetPokemonBySlotIndex(SaveData_GetParty(f->saveData), 0);
            fprintf(sWrite, ",\"bw2_requested\":%d,\"safari_balls\":%d,\"bw2_assets\":%d,\"marsh_species\":%d,\"marsh_caught\":%d",
                SIM_Config_prj_GetConfig()->bw2BattleVisuals, *FieldOverworldState_GetSafariBallCount(SaveData_GetFieldOverworldState(f->saveData)), sBwAssets, sMarshSpecies,
                sMarshSpecies && Pokedex_HasCaughtSpecies(SaveData_GetPokedex(f->saveData), sMarshSpecies));
            fprintf(sWrite, ",\"lead_moves\":[");
            for (int i = 0; i < 4; i++) {
                fprintf(sWrite, "%s%u", i ? "," : "", Pokemon_GetValue(lead, MON_DATA_MOVE1 + i, NULL));
            }
            fprintf(sWrite, "]");
        }
        const BagItem *pockets[] = { bag->items, bag->keyItems, bag->tmHms, bag->mail, bag->medicine, bag->berries, bag->pokeballs, bag->battleItems };
        const int sizes[] = { ITEM_POCKET_SIZE, KEY_ITEM_POCKET_SIZE, TMHM_POCKET_SIZE, MAIL_POCKET_SIZE, MEDICINE_POCKET_SIZE, BERRY_POCKET_SIZE, POKEBALL_POCKET_SIZE, BATTLE_ITEM_POCKET_SIZE };
        fprintf(sWrite, ",\"money\":%u,\"inventory\":[", TrainerInfo_Money(SaveData_GetTrainerInfo(f->saveData)));
        int firstItem = 1;
        for (int p = 0; p < 8; p++) {
            for (int i = 0; i < sizes[p]; i++) {
                if (pockets[p][i].item && pockets[p][i].quantity) {
                    fprintf(sWrite, "%s[%u,%u]", firstItem ? "" : ",", pockets[p][i].item, pockets[p][i].quantity);
                    firstItem = 0;
                }
            }
        }
        PCBoxes *boxes = SaveData_GetPCBoxes(f->saveData);
        fprintf(sWrite, "],\"boxed\":[");
        int firstBoxMon = 1;
        for (int box = 0; box < MAX_PC_BOXES; box++) {
            for (int slot = 0; slot < MAX_MONS_PER_BOX; slot++) {
                u32 species = PCBoxes_GetBoxMonData(boxes, box, slot, MON_DATA_SPECIES, NULL);
                if (species) {
                    fprintf(sWrite, "%s[%d,%d,%u,%u]", firstBoxMon ? "" : ",", box, slot, species, PCBoxes_GetBoxMonData(boxes, box, slot, MON_DATA_PERSONALITY, NULL));
                    firstBoxMon = 0;
                }
            }
        }
        fprintf(sWrite, "]");
        Party *party = SaveData_GetParty(f->saveData);
        int count = Party_GetCurrentCount(party);
        if (count > 0) {
            fprintf(sWrite, ",\"lead_status\":%u", Pokemon_GetValue(Party_GetPokemonBySlotIndex(party, 0), MON_DATA_STATUS, NULL));
        }
        TrainerInfo *trainer = SaveData_GetTrainerInfo(f->saveData);
        fprintf(sWrite, ",\"party\":%d,\"badge\":%d", count, TrainerInfo_HasBadge(trainer, 0));
        fprintf(sWrite, ",\"forest_badge\":%d,\"relic_badge\":%d", TrainerInfo_HasBadge(trainer, 1), TrainerInfo_HasBadge(trainer, 4));
        int badges = 0;
        for (int badge = 0; badge < MAX_BADGES; badge++) {
            badges |= TrainerInfo_HasBadge(trainer, badge) << badge;
        }
        fprintf(sWrite, ",\"badges\":%d", badges);
        fprintf(sWrite, ",\"mons\":[");
        for (int i = 0; i < count; i++) {
            Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
            fprintf(sWrite, "%s[%u,%u,%u,%u,%u,%u,%u]", i ? "," : "", Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL), Pokemon_GetValue(mon, MON_DATA_LEVEL, NULL), Pokemon_GetValue(mon, MON_DATA_HP, NULL), Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL), Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL), Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL), Pokemon_GetValue(mon, MON_DATA_HELD_ITEM, NULL));
        }
        fprintf(sWrite, "]");
        VarsFlags *vars = SaveData_GetVarsFlags(f->saveData);
        if (SystemFlag_CheckGameCompleted(vars)) {
            // The record accessor decodes and re-encodes its argument.
            GameRecords records = *SaveData_GetGameRecords(f->saveData);
            fprintf(sWrite, ",\"league_victories\":%u", GameRecords_GetRecordValue(&records, RECORD_TIMES_ENTERED_HALL_OF_FAME));
        }
        fprintf(sWrite, ",\"vars\":[");
        for (int i = 0; i < NUM_VARS; i++) {
            fprintf(sWrite, "%s%u", i ? "," : "", vars->vars[i]);
        }
        fprintf(sWrite, "],\"flags\":\"");
        for (int i = 0; i < NUM_FLAGS / 8; i++) {
            fprintf(sWrite, "%02x", vars->flags[i]);
        }
        fprintf(sWrite, "\",\"roark_returned\":%d", VarsFlags_CheckFlag(vars, FLAG_ROARK_RETURNED_TO_OREBURGH_GYM));
        fprintf(sWrite, ",\"bicycle\":%d,\"explorer_kit\":%d,\"fantina_ready\":%d", VarsFlags_CheckFlag(vars, FLAG_RECEIVED_BICYCLE), VarsFlags_CheckFlag(vars, FLAG_RECEIVED_EXPLORER_KIT), VarsFlags_CheckFlag(vars, FLAG_HIDE_HEARTHOME_CITY_GYM_GUIDE));
        if (f->runningFieldMap && f->playerAvatar != NULL && f->mapObjMan != NULL) {
            int x = PlayerAvatar_GetXPos(f->playerAvatar), z = PlayerAvatar_GetZPos(f->playerAvatar);
            int clockState = -1;
            if (f->location->mapHeaderID == MAP_HEADER_ETERNA_CITY_GYM) {
                PersistedMapFeatures *features = MiscSaveBlock_GetPersistedMapFeatures(f->saveData);
                if (PersistedMapFeatures_GetID(features) == DYNAMIC_MAP_FEATURES_ETERNA_GYM) {
                    const EternaGymClockPersistedFeature *clock = PersistedMapFeatures_GetBuffer(features, DYNAMIC_MAP_FEATURES_ETERNA_GYM);
                    clockState = clock->state;
                    fprintf(sWrite, ",\"eterna_clock\":%d", clockState);
                }
            }
            fprintf(sWrite, ",\"avatar_state\":%d", PlayerAvatar_GetPlayerState(f->playerAvatar));
            if (f->location->mapHeaderID == MAP_HEADER_HEARTHOME_CITY_GYM_TRAINER_ROOM_1 || f->location->mapHeaderID == MAP_HEADER_HEARTHOME_CITY_GYM_TRAINER_ROOM_2) {
                PersistedMapFeatures *features = MiscSaveBlock_GetPersistedMapFeatures(f->saveData);
                if (PersistedMapFeatures_GetID(features) == DYNAMIC_MAP_FEATURES_HEARTHOME_GYM) {
                    const HearthomeGymPersistedFeatures *gym = PersistedMapFeatures_GetBuffer(features, DYNAMIC_MAP_FEATURES_HEARTHOME_GYM);
                    if (gym->initialized) {
                        fprintf(sWrite, ",\"hearthome_clue\":[%d,%d,%d]", gym->clueX, gym->clueZ, gym->correctDoorID);
                    }
                }
            }
            fprintf(sWrite, ",\"field\":{\"map\":%d,\"matrix\":%u,\"x\":%d,\"z\":%d,\"dir\":%d,\"busy\":%d,\"moving\":%d,\"objects\":[", f->location->mapHeaderID, MapHeader_GetMapMatrixID(f->location->mapHeaderID), x, z, PlayerAvatar_GetFacingDir(f->playerAvatar), FieldSystem_IsRunningTask(f) || f->processManager->pause, PlayerAvatar_GetMoveState(f->playerAvatar));
            MapObject *obj;
            int index = 0, first = 1;
            while (MapObjectMan_FindObjectWithStatus(f->mapObjMan, &obj, &index, 1)) {
                fprintf(sWrite, "%s[%u,%d,%d,%u,%d]", first ? "" : ",", MapObject_GetLocalID(obj), MapObject_GetX(obj), MapObject_GetZ(obj), MapObject_GetScript(obj), MapObject_GetY(obj));
                first = 0;
            }
            fprintf(sWrite, "],\"social\":[");
            index = 0;
            first = 1;
            while (MapObjectMan_FindObjectWithStatus(f->mapObjMan, &obj, &index, MAP_OBJ_STATUS_0)) {
                const SocialPose *pose = PeopleSocial_Get(obj);
                if (pose) {
                    fprintf(sWrite, "%s[%u,%d,%d,%d,%d,%d,%d,%d]", first ? "" : ",", MapObject_GetLocalID(obj),
                        pose->nature, pose->action, pose->other, pose->action ? pose->dir : MapObject_GetFacingDir(obj),
                        pose->symbol, pose->lift, pose->lean);
                    first = 0;
                }
            }
            fprintf(sWrite, "]");
            const FollowerWorld *world = FollowingPokemon_GetWorld(f);
            if (world) {
                MapObject *follower = OverworldPokemon_GetObject(f, FollowingPokemon_GetHandle(f));
                fprintf(sWrite, ",\"follower\":{\"x\":%d,\"z\":%d,\"dir\":%d,\"interest\":%d,\"target\":[%d,%d],\"asleep\":%d}",
                    MapObject_GetX(follower), MapObject_GetZ(follower), OverworldPokemon_VisualFacing(follower),
                    world->kind, world->x, world->z, OverworldPokemon_IsAsleep(follower));
            }
            const LocalScene *scene = LocalScenes_GetSnapshot(f);
            fprintf(sWrite, ",\"rare_event\":%d,\"discoveries\":%u", scene && scene->count ? scene->event : 0, (unsigned)RunConfig_Get()->discoveries);
            fprintf(sWrite, ",\"local_scenes\":[");
            for (int i = 0; scene && i < scene->count; i++) {
                const LocalSceneActor *a = &scene->actors[i];
                fprintf(sWrite, "%s[\"%s\",%d,%d,%.2f,%.2f,%d,%.2f,%d]", i ? "," : "", scene->name,
                    a->graphics, a->species, a->x, a->z, a->dir, a->lift, a->effect);
            }
            fputc(']', sWrite);
            const WildlifeSighting *sightings;
            int sightingCount = FieldWildlife_GetSightings(f, &sightings);
            fprintf(sWrite, ",\"comfort\":%.2f,\"wildlife\":[", FieldWildlife_Comfort());
            for (int i = 0; i < sightingCount; i++) {
                const WildlifeSighting *a = &sightings[i];
                fprintf(sWrite, "%s[%d,%.2f,%.2f,%.2f,\"%s\"]", i ? "," : "", a->species, a->x, a->z, a->height, a->action);
            }
            fprintf(sWrite, "],\"walking_species\":%d", FollowingPokemon_VisibleSpecies(f));
            const WildlifeMember *members;
            int membersCount = FieldWildlife_GetGroup(f, &members);
            fputs(",\"wildlife_group\":[", sWrite);
            for (int i = 0; i < membersCount; i++) {
                const WildlifeMember *m = &members[i];
                fprintf(sWrite, "%s[%d,%d,%d,%.3f,%.3f]", i ? "," : "", m->species, m->index, m->personality, m->confidence, m->encouragement);
            }
            fputc(']', sWrite);
            FieldBirdFlock flocks[16];
            int flockCount = FieldBirds_GetFlocks(flocks, NELEMS(flocks));
            fprintf(sWrite, ",\"birds\":[");
            for (int i = 0; i < flockCount; i++) {
                const FieldBirdFlock *flock = &flocks[i];
                fprintf(sWrite, "%s[%d,%d,%d,%d,%d,%d]", i == 0 ? "" : ",", flock->species, flock->count, flock->x, flock->z, flock->overhead, flock->startled);
            }
            fputc(']', sWrite);
            fprintf(sWrite, ",\"wild\":[");
            OverworldEncounterSnapshot actors[OVERWORLD_ENCOUNTER_CAPACITY];
            int actorCount = 0;
            first = 1;
            for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
                OverworldEncounterSnapshot wild;
                if (OverworldEncounters_GetSnapshot(f, i, &wild)) {
                    actors[actorCount++] = wild;
                    fprintf(sWrite, "%s[%d,%d,%d,%d,%d,%u,%u,%u,%d,%d,%d]", first ? "" : ",", wild.species, wild.level, wild.x, wild.z, wild.state, wild.personality, wild.herd, wild.track, wild.activity, wild.step, wild.facing);
                    first = 0;
                }
            }
            fprintf(sWrite, "],\"cries\":[");
            first = 1;
            for (int i = 0; i < actorCount; i++) {
                if (actors[i].cry) {
                    fprintf(sWrite, "%s[%u,%d]", first ? "" : ",", actors[i].personality, actors[i].cry);
                    first = 0;
                }
            }
            fprintf(sWrite, "],\"quirks\":[");
            first = 1;
            for (int i = 0; i < actorCount; i++) {
                const OverworldEncounterSnapshot *w = &actors[i];
                if (w->pose.still || w->pose.alpha || (w->activity >= WILD_ACTIVITY_TREE_RUN && w->activity <= WILD_ACTIVITY_CHOMP)) {
                    fprintf(sWrite, "%s[%u,%d,%d,%d,%d,%d,%d]", first ? "" : ",", w->personality, w->pose.still, w->pose.alpha,
                        w->pose.accent, w->leg, w->targetX, w->targetZ);
                    first = 0;
                }
            }
            fprintf(sWrite, "],\"reactions\":[");
            first = 1;
            for (int i = 0; i < actorCount; i++) {
                const OverworldEncounterSnapshot *w = &actors[i];
                if (w->event) {
                    fprintf(sWrite, "%s[%u,%d,%d,%d,%d]", first ? "" : ",", w->personality, w->event, w->eventX, w->eventZ, w->witness);
                    first = 0;
                }
            }
            fprintf(sWrite, "],\"play\":[");
            const WildPlay *play = OverworldEncounters_GetPlay(f, 0);
            if (play) {
                fprintf(sWrite, "%d,%d,%d,%d", play->kind, play->x, play->z, play->age);
            }
            fprintf(sWrite, "],\"nests\":[");
            OverworldNest nests[WILD_NEST_LIMIT];
            int nestCount = OverworldEncounters_GetNests(f, nests, NELEMS(nests));
            for (int i = 0; i < nestCount; i++) {
                const WildNest *nest = &nests[i].nest;
                fprintf(sWrite, "%s[%u,%d,%d,%d,%d,%d]", i ? "," : "", nests[i].personality, nest->x, nest->z,
                    nest->material, nest->layers, nest->phase);
            }
            fprintf(sWrite, "],\"feeding\":[");
            first = 1;
            for (int i = 0; i < nestCount; i++) {
                if (nests[i].nest.berry) {
                    fprintf(sWrite, "%s[%u,%d]", first ? "" : ",", nests[i].personality, nests[i].nest.berry);
                    first = 0;
                }
            }
            fprintf(sWrite, "],\"families\":[");
            first = 1;
            for (int i = 0; i < actorCount; i++) {
                const OverworldEncounterSnapshot *w = &actors[i];
                if (w->hasParent) {
                    fprintf(sWrite, "%s[%u,%u,%d]", first ? "" : ",", w->parent, w->personality, w->care);
                    first = 0;
                }
            }
            fprintf(sWrite, "],\"territories\":[");
            first = 1;
            for (int i = 0; i < actorCount; i++) {
                const OverworldEncounterSnapshot *w = &actors[i];
                if (w->territorial) {
                    fprintf(sWrite, "%s[%u,%d,%d,%d,%d,%d,%d,%d]", first ? "" : ",", w->personality, w->left, w->top,
                        w->right, w->bottom, w->patrolX, w->patrolZ, w->challenging);
                    first = 0;
                }
            }
            fprintf(sWrite, "]");
            const WildForage *visit = OverworldEncounters_GetForage(f);
            fprintf(sWrite, ",\"forage\":[");
            if (visit != NULL) {
                fprintf(sWrite, "%d,%d,%d,%d", visit->x, visit->z, visit->berry, visit->age);
            }
            fprintf(sWrite, "],\"berry_patches\":[");
            index = 0;
            first = 1;
            while (MapObjectMan_FindObjectWithStatus(f->mapObjMan, &obj, &index, MAP_OBJ_STATUS_0)) {
                if (BerryPatchGraphics_IsBerryPatch(MapObject_GetGraphicsID(obj))) {
                    fprintf(sWrite, "%s[%d,%d,%d,%d,%d]", first ? "" : ",", MapObject_GetX(obj), MapObject_GetZ(obj),
                        BerryPatches_GetGrowthStage(f, obj), BerryPatches_GetBerryID(f, obj), BerryPatches_GetYield(f, obj));
                    first = 0;
                }
            }
            fprintf(sWrite, "]");
            // [species, level, end x, end z, start x, start z, prints, found]
            fprintf(sWrite, ",\"tracks\":[");
            first = 1;
            for (int i = 0; i <= WILD_TRACK_TRAILS; i++) {
                const WildTrail *trail = i < WILD_TRACK_TRAILS ? WildTracks_Get(i) : WildScenes_GetTrail();
                if (trail != NULL) {
                    fprintf(sWrite, "%s[%d,%d,%d,%d,%d,%d,%d,%d]", first ? "" : ",", trail->species, trail->level, trail->endX, trail->endZ, (int)(trail->prints[0].x / 16), (int)(trail->prints[0].z / 16), trail->count, WildTracks_IsFound(trail->key));
                    first = 0;
                }
            }
            fprintf(sWrite, "],\"snorlax\":%d", RunConfig_Get()->snorlax);
            const GameTime *now = SaveData_GetGameTime(f->saveData);
            fprintf(sWrite, ",\"clock\":[%d,%d,%d]", now->time.hour, now->time.minute, now->time.second);
            // [road, back, kind, partner, x, z, resting]
            fprintf(sWrite, ",\"travellers\":[");
            first = 1;
            for (int i = 0; i < TRAVELLERS_MAX; i++) {
                TravellerSnapshot traveller;
                if (Travellers_GetSnapshot(f, i, &traveller)) {
                    fprintf(sWrite, "%s[%d,%d,%d,%d,%d,%d,%d,%d,%d]", first ? "" : ",", traveller.road, traveller.back, traveller.kind, traveller.partner, traveller.x, traveller.z, traveller.resting, traveller.person, traveller.wish);
                    first = 0;
                }
            }
            fprintf(sWrite, "]");
            // Species that visit the zone now: on land, on water
            fprintf(sWrite, ",\"visitors\":[");
            for (int water = FALSE; water <= TRUE; water++) {
                WildVisitors visitors = { 0 };
                if (MapHeader_HasWildEncounters(f->location->mapHeaderID)) {
                    WildVisitors_Now(f, f->location->mapHeaderID, MapHeaderData_GetWildEncounters(f), water, &visitors);
                }
                fprintf(sWrite, water ? ",[" : "[");
                for (int i = 0; i < visitors.count; i++) {
                    fprintf(sWrite, "%s%u", i ? "," : "", visitors.species[i]);
                }
                fprintf(sWrite, "]");
            }
            fprintf(sWrite, "]");
            if (f->location->mapHeaderID == MAP_HEADER_UNION_ROOM && f->unk_7C) {
                fprintf(sWrite, ",\"union_partner\":%d", sub_0205B774(f->unk_7C, 0) != NULL);
            }
            fprintf(sWrite, ",\"weather\":%u", FieldOverworldState_GetWeather(SaveData_GetFieldOverworldState(f->saveData)));
            fprintf(sWrite, ",\"height\":%d", PlayerAvatar_GetPos(f->playerAvatar)->y);
            if (f->location->mapHeaderID == MAP_HEADER_VEILSTONE_CITY_GYM) {
                // Its other objects with this local ID are tire stacks (overlay008/gym_features.c).
                fprintf(sWrite, ",\"punching_bags\":[");
                index = 0, first = 1;
                while (MapObjectMan_FindObjectWithStatus(f->mapObjMan, &obj, &index, 1)) {
                    if (MapObject_GetLocalID(obj) == 0xFD && MapObject_GetDataAt(obj, 0)) {
                        fprintf(sWrite, "%s[%d,%d]", first ? "" : ",", MapObject_GetX(obj), MapObject_GetZ(obj));
                        first = 0;
                    }
                }
                fprintf(sWrite, "]");
            }
            if (f->location->mapHeaderID == MAP_HEADER_CANALAVE_CITY_GYM) {
                PersistedMapFeatures *features = MiscSaveBlock_GetPersistedMapFeatures(f->saveData);
                if (PersistedMapFeatures_GetID(features) == DYNAMIC_MAP_FEATURES_CANALAVE_GYM) {
                    const CanalaveGymPersistedFeature *gym = PersistedMapFeatures_GetBuffer(features, DYNAMIC_MAP_FEATURES_CANALAVE_GYM);
                    fprintf(sWrite, ",\"canalave_platforms\":%d", gym->platformStates);
                }
            }
            DistWorldSnapshot(f);
            int map = f->location->mapHeaderID;
            if ((map >= MAP_HEADER_MT_CORONET_1F_SOUTH && map <= MAP_HEADER_MT_CORONET_6F)
                || (map >= MAP_HEADER_GALACTIC_HQ_1F && map <= MAP_HEADER_GALACTIC_HQ_B2F)
                || (map >= MAP_HEADER_VICTORY_ROAD_1F && map <= MAP_HEADER_VICTORY_ROAD_B1F)) {
                WalkMovesSnapshot(f, x, z);
            }
            if (f->location->mapHeaderID >= MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_1 && f->location->mapHeaderID <= MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_3) {
                PersistedMapFeatures *features = MiscSaveBlock_GetPersistedMapFeatures(f->saveData);
                if (PersistedMapFeatures_GetID(features) == DYNAMIC_MAP_FEATURES_SUNYSHORE_GYM) {
                    const SunyshoreGymPersistedFeatures *gym = PersistedMapFeatures_GetBuffer(features, DYNAMIC_MAP_FEATURES_SUNYSHORE_GYM);
                    fprintf(sWrite, ",\"sunyshore_gym\":[%d,%d]", gym->roomID, gym->rotationState);
                }
            }
            if (f->location->mapHeaderID == MAP_HEADER_PASTORIA_CITY_GYM) {
                PastoriaGymSnapshot(f, x, z);
            } else {
                sPastoriaWater = -1;
            }
            static int lastMap = -1, lastX = -1, lastZ = -1, lastBusy = -1, lastClock = -1;
            int busy = FieldSystem_IsRunningTask(f) || f->processManager->pause;
            if (f->terrainCollisionMan != NULL && (lastMap != f->location->mapHeaderID || x != lastX || z != lastZ || busy != lastBusy || clockState != lastClock)) {
                fprintf(sWrite, ",\"grid\":\"");
                for (int dz = -8; dz <= 8; dz++) {
                    for (int dx = -8; dx <= 8; dx++) {
                        u16 attr = 0xffff;
                        if (x + dx >= 0 && z + dz >= 0) {
                            f->terrainCollisionMan->getTileAttributes(f, x + dx, z + dz, &attr);
                            if (attr != 0xffff && f->location->mapHeaderID == MAP_HEADER_ETERNA_CITY_GYM) {
                                BOOL collision;
                                if (DynamicMapFeatures_CheckCollision(f, x + dx, z + dz, PlayerAvatar_GetPos(f->playerAvatar)->y, &collision) && collision) {
                                    attr |= 0x8000;
                                }
                            }
                        }
                        fprintf(sWrite, "%04x", attr);
                    }
                }
                fprintf(sWrite, "\"");
                if (f->location->mapHeaderID == MAP_HEADER_VEILSTONE_CITY_GYM) {
                    // The whole gym, one collision bit per tile, for the punching bag puzzle
                    fprintf(sWrite, ",\"gym_walls\":\"");
                    for (int tileZ = 0; tileZ < 32; tileZ++) {
                        for (int tileX = 0; tileX < 32; tileX++) {
                            fprintf(sWrite, "%d", TerrainCollisionManager_CheckCollision(f, tileX, tileZ) != FALSE);
                        }
                    }
                    fprintf(sWrite, "\"");
                }
                lastMap = f->location->mapHeaderID;
                lastX = x;
                lastZ = z;
                lastBusy = busy;
                lastClock = clockState;
            }
            fprintf(sWrite, "}");
        }
    }
    fprintf(sWrite, "}\n");
    if (fflush(sWrite) != 0) {
        Fail("controller disconnected");
    }
}

u32 AutoplayTest_ReadPad(u32 physicalPad)
{
    if (sEnabled == -1) {
        const char *fdText = getenv("PLATINUM_STORY_TEST_FD");
        sEnabled = fdText != NULL;
        if (sEnabled) {
            char *end;
            long fd = strtol(fdText, &end, 10);
            if (*end || fd < 3) {
                Fail("invalid controller descriptor");
            }
            sRead = fdopen(dup(fd), "r");
            sWrite = fdopen(dup(fd), "w");
            if (!sRead || !sWrite) {
                Fail("cannot open controller descriptor");
            }
            setvbuf(sRead, NULL, _IONBF, 0);
        }
    }
    if (!sEnabled) {
        return physicalPad;
    }
    sFrame++;
    sPhysicalPad = physicalPad;
    Snapshot();
    struct pollfd wait = { fileno(sRead), POLLIN, 0 };
    int result;
    do {
        result = poll(&wait, 1, 30000);
    } while (result < 0 && errno == EINTR);
    if (result <= 0) {
        Fail("controller timed out");
    }
    char line[256], extra;
    unsigned pad;
    int fixture, shot;
    if (!fgets(line, sizeof(line), sRead)
        || sscanf(line, "%u %d %d %d %d %c", &pad, &sTouchX, &sTouchY, &fixture, &shot, &extra) != 5
        || (pad > 0xfff && pad != PASS_THROUGH_PAD) || sTouchX < -1 || sTouchX > 255 || sTouchY < -1 || sTouchY > 191
        || (fixture < 0 || fixture > 10) || (shot != 0 && shot != 1)) {
        Fail("invalid controller command");
    }
    if (fixture == 10) {
        InstallLinkSupplies(DEBUG_GetFieldSystem());
    } else if (fixture == 8) {
        // PLATINUM_LINK_FUZZ=SEED:PACKETS_PER_FRAME
        unsigned seed = 1, perFrame = 1;
        sscanf(getenv("PLATINUM_LINK_FUZZ") ? getenv("PLATINUM_LINK_FUZZ") : "", "%u:%u", &seed, &perFrame);
        LinkFuzz_Start(seed, perFrame);
    } else if (fixture == 9) {
        LinkFuzz_Stop();
    } else if (fixture >= 6) {
        InstallTradeFixture(DEBUG_GetFieldSystem(), fixture);
    } else if (fixture >= 3) {
        StartInteractionEncounter(DEBUG_GetFieldSystem(), fixture);
    } else if (fixture == 2) {
        InstallInteractionFixture(DEBUG_GetFieldSystem());
    } else if (fixture == 1) {
        InstallFixture(DEBUG_GetFieldSystem());
    }
    LinkFuzz_Frame();
    if (shot) {
        SIM_Autopilot_RequestShot("story-test.ppm");
    }
    sPassThrough = pad == PASS_THROUGH_PAD;
    return sPassThrough ? physicalPad : pad;
}

void AutoplayTest_Touch(TPData *touch)
{
    if (sEnabled != 1 || sPassThrough) {
        return;
    }
    touch->touch = sTouchX >= 0 && sTouchY >= 0;
    touch->validity = TP_VALIDITY_VALID;
    touch->x = touch->touch ? sTouchX : 0;
    touch->y = touch->touch ? sTouchY : 0;
}
