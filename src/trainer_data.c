#include "trainer_data.h"

#include "constants/battle.h"
#include "constants/pokemon.h"
#include "generated/battle_backgrounds.h"
#include "generated/battle_terrains.h"
#include "generated/trainer_message_types.h"
#include "generated/trainers.h"

#include "struct_defs/trainer.h"

#include "data/trainer_class_genders.h"

#include "charcode_util.h"
#include "field_battle_data_transfer.h"
#include "heap.h"
#include "math_util.h"
#include "message.h"
#include "narc.h"
#include "party.h"
#include "pokemon.h"
#include "savedata.h"
#include "savedata_misc.h"
#include "string_gf.h"

#include "port/gameplay/gym_leader_shuffle.h"
#include "port/gameplay/starter_randomizer.h"
#include "port/gameplay/trainer_randomizer.h"
#include "port/gameplay/traveller_battles.h"

static void TrainerData_BuildParty(FieldBattleDTO *dto, int battler, SaveData *saveData, enum HeapID heapID);
static u16 TrainerData_PartySpecies(SaveData *saveData, SaveData *starterSave, u16 trainerID, u8 trainerClass, int slot, u16 species, u8 level);

void Trainer_Encounter(FieldBattleDTO *dto, const SaveData *saveData, enum HeapID heapID)
{
    Trainer trdata;
    MessageLoader *msgLoader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_NPC_TRAINER_NAMES, heapID);
    const charcode_t *rivalName = MiscSaveBlock_RivalName(SaveData_MiscSaveBlockConst(saveData));

    for (int i = 0; i < MAX_BATTLERS; i++) {
        if (!dto->trainerIDs[i]) {
            continue;
        }

        // shuffledGymLeaders: battle as the hosted leader, so the name, sprite and battle lines follow.
        dto->trainerIDs[i] = GymLeaderShuffle_RemapTrainer((SaveData *)saveData, dto->trainerIDs[i]);
        Trainer_Load(dto->trainerIDs[i], &trdata);
        dto->trainer[i] = trdata;

        if (trdata.header.trainerType == TRAINER_CLASS_RIVAL) {
            CharCode_Copy(dto->trainer[i].name, rivalName);
        } else {
            String *trainerName = TravellerBattles_IsVirtual(dto->trainerIDs[i])
                ? TravellerBattles_NewName(dto->trainerIDs[i], heapID)
                : MessageLoader_GetNewString(msgLoader, dto->trainerIDs[i]);
            String_ToChars(trainerName, dto->trainer[i].name, TRAINER_NAME_LEN + 1);
            String_Free(trainerName);
        }

        u8 genderMod = TrainerClass_Gender(trdata.header.trainerType) == GENDER_FEMALE ? 120 : 136;
        if (TravellerBattles_IsVirtual(dto->trainerIDs[i])) {
            TravellerBattles_BuildParty(dto->parties[i], heapID);
        } else if (GymLeaderShuffle_BuildParty((SaveData *)saveData, dto->trainerIDs[i], dto->parties[i], dto->trainer[i].header.items, genderMod, heapID)) {
            dto->trainer[i].header.partySize = Party_GetCurrentCount(dto->parties[i]);
        } else {
            TrainerData_BuildParty(dto, i, (SaveData *)saveData, heapID);
        }
    }

    if (dto->trainerIDs[1] == TRAINER_CHAMPION_IRIS) {
        dto->background = BACKGROUND_CYNTHIA;
        dto->terrain = TERRAIN_BUILDING;
    }
    dto->battleType |= trdata.header.battleType;
    MessageLoader_Free(msgLoader);
}

u32 Trainer_LoadParam(int trainerID, enum TrainerDataParam paramID)
{
    // TODO: can this be trainerheader?
    u32 result;
    Trainer trdata;

    Trainer_Load(trainerID, &trdata);

    switch (paramID) {
    case TRDATA_TYPE:
        result = trdata.header.monDataType;
        break;

    case TRDATA_CLASS:
        result = trdata.header.trainerType;
        break;

    case TRDATA_SPRITE:
        result = trdata.header.sprite;
        break;

    case TRDATA_PARTY_SIZE:
        result = trdata.header.partySize;
        break;

    case TRDATA_ITEM_1:
    case TRDATA_ITEM_2:
    case TRDATA_ITEM_3:
    case TRDATA_ITEM_4:
        result = trdata.header.items[paramID - TRDATA_ITEM_1];
        break;

    case TRDATA_AI_MASK:
        result = trdata.header.aiMask;
        break;

    case TRDATA_BATTLE_TYPE:
        result = trdata.header.battleType;
        break;
    }

    return result;
}

BOOL Trainer_HasMessageType(int trainerID, enum TrainerMessageType msgType, enum HeapID heapID)
{
    NARC *narc; // must declare up here to match
    u16 offset, data[2];

    if (TravellerBattles_IsVirtual(trainerID)) {
        return TravellerBattles_HasMessage(msgType);
    }

    BOOL result = FALSE;
    int size = NARC_GetMemberSizeByIndexPair(NARC_INDEX_POKETOOL__TRMSG__TRTBL, 0);
    NARC_ReadFromMemberByIndexPair(&offset, NARC_INDEX_POKETOOL__TRMSG__TRTBLOFS, 0, trainerID * 2, 2);
    narc = NARC_ctor(NARC_INDEX_POKETOOL__TRMSG__TRTBL, heapID);

    while (offset != size) {
        NARC_ReadFromMember(narc, 0, offset, 4, data);

        if (data[0] == trainerID && data[1] == msgType) {
            result = TRUE;
            break;
        }

        if (data[0] != trainerID) {
            break;
        }

        offset += 4;
    }

    NARC_dtor(narc);
    return result;
}

void Trainer_LoadMessage(int trainerID, enum TrainerMessageType msgType, String *string, enum HeapID heapID)
{
    NARC *narc; // must declare up here to match
    u16 offset, data[2];

    if (TravellerBattles_IsVirtual(trainerID)) {
        TravellerBattles_LoadMessage(msgType, string, heapID);
        return;
    }

    int size = NARC_GetMemberSizeByIndexPair(NARC_INDEX_POKETOOL__TRMSG__TRTBL, 0);
    NARC_ReadFromMemberByIndexPair(&offset, NARC_INDEX_POKETOOL__TRMSG__TRTBLOFS, 0, trainerID * 2, 2);
    narc = NARC_ctor(NARC_INDEX_POKETOOL__TRMSG__TRTBL, heapID);

    while (offset != size) {
        NARC_ReadFromMember(narc, 0, offset, 4, data);

        if (data[0] == trainerID && data[1] == msgType) {
            MessageBank_GetStringFromNARC(NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_NPC_TRAINER_MESSAGES, offset / 4, heapID, string);
            break;
        }

        offset += 4;
    }

    NARC_dtor(narc);

    if (offset == size) {
        String_Clear(string);
    }
}

void Trainer_Load(int trainerID, Trainer *trdata)
{
    if (TravellerBattles_IsVirtual(trainerID)) {
        TravellerBattles_Load(trainerID, trdata);
        return;
    }

    NARC_ReadWholeMemberByIndexPair(trdata, NARC_INDEX_POKETOOL__TRAINER__TRDATA, trainerID);
}

void Trainer_LoadParty(int trainerID, void *trparty)
{
    if (TravellerBattles_IsVirtual(trainerID)) {
        TravellerBattles_LoadParty(trparty);
        return;
    }

    NARC_ReadWholeMemberByIndexPair(trparty, NARC_INDEX_POKETOOL__TRAINER__TRPOKE, trainerID);
}

u8 TrainerClass_Gender(int trclass)
{
    return sTrainerClassGender[trclass];
}

// randomizedStarters: the rival's and counterpart's starter lines follow the player's mapping.
// shuffledGymLeaders: gym trainers take the hosted leader's type.
// A remapped Pokemon keeps the level-up moves InitWith gave it; the stored moves belong to the original species.
// randomizedTrainers: last, so the rival's remapped starter line is already one of the save's starters and stays.
static u16 TrainerData_PartySpecies(SaveData *saveData, SaveData *starterSave, u16 trainerID, u8 trainerClass, int slot, u16 species, u8 level)
{
    u16 mapped = StarterRandomizer_MapSpecies(starterSave, GymLeaderShuffle_GymTrainerSpecies(saveData, trainerID, slot, species));
    return TrainerRandomizer_MapSpecies(trainerID, trainerClass, mapped, level);
}

/**
 * @brief Build the party for a trainer as loaded in the FieldBattleDTO struct.
 *
 * @param dto  The parent FieldBattleDTO struct containing trainer data.
 * @param battler       Which battler's party is to be loaded.
 * @param heapID        Heap on which to perform any allocations.
 */
static void TrainerData_BuildParty(FieldBattleDTO *dto, int battler, SaveData *saveData, enum HeapID heapID)
{
    // must make declarations C89-style to match
    void *buf;
    int i, j;
    u32 genderMod, rnd, oldSeed;
    u8 ivs;
    Pokemon *mon;

    oldSeed = LCRNG_GetSeed();

    u8 trainerClass = dto->trainer[battler].header.trainerType;
    SaveData *starterSave = trainerClass == TRAINER_CLASS_RIVAL || trainerClass == TRAINER_CLASS_DP_PLAYER_MALE || trainerClass == TRAINER_CLASS_DP_PLAYER_FEMALE
        ? saveData
        : NULL;

    // alloc enough space to support the maximum possible data size
    Party_InitWithCapacity(dto->parties[battler], MAX_PARTY_SIZE);
    buf = Heap_Alloc(heapID, sizeof(TrainerMonCompetitive) * MAX_PARTY_SIZE);
    mon = Pokemon_New(heapID);

    Trainer_LoadParty(dto->trainerIDs[battler], buf);

    // determine which magic gender-specific modifier to use for the RNG function
    genderMod = TrainerClass_Gender(dto->trainer[battler].header.trainerType) == GENDER_FEMALE
        ? 120
        : 136;

    switch (dto->trainer[battler].header.monDataType) {
    case TRDATATYPE_COMPETITIVE: {
        TrainerMonCompetitive *trmon = buf;
        for (i = 0; i < dto->trainer[battler].header.partySize; i++) {
            TrainerMonWithMovesAndItem *base = &trmon[i].base;
            u16 species = base->species & 0x3FF;
            u8 form = base->species >> TRAINER_MON_FORM_SHIFT;
            rnd = LCRNG_Next();
            rnd = rnd - rnd % 25 + trmon[i].nature;
            ivs = base->ivScale * MAX_IVS_SINGLE_STAT / MAX_IV_SCALE;
            Pokemon_InitWith(mon, TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, base->level), base->level, ivs, TRUE, rnd, OTID_NOT_SHINY, 0);
            Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &base->item);
            if (TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, base->level) == species) {
                Pokemon_SetValue(mon, MON_DATA_ABILITY, &trmon[i].ability);
            }
            Pokemon_SetValue(mon, MON_DATA_FORM, &form);
            for (j = 0; j < 6; j++) {
                Pokemon_SetValue(mon, MON_DATA_HP_EV + j, &trmon[i].evs[j]);
            }
            for (j = 0; j < LEARNED_MOVES_MAX && TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, base->level) == species; j++) {
                Pokemon_SetMoveSlot(mon, base->moves[j], j);
            }
            Pokemon_SetArceusForm(mon);
            Pokemon_CalcLevelAndStats(mon);
            Pokemon_SetBallSeal(base->cbSeal, mon, heapID);
            Party_AddPokemon(dto->parties[battler], mon);
        }
        break;
    }

    case TRDATATYPE_BASE: {
        TrainerMonBase *trmon = (TrainerMonBase *)buf;
        for (i = 0; i < dto->trainer[battler].header.partySize; i++) {
            u16 species = trmon[i].species & 0x3FF;
            u8 form = (trmon[i].species & 0xFC00) >> TRAINER_MON_FORM_SHIFT;

            rnd = trmon[i].ivScale + trmon[i].level + species + dto->trainerIDs[battler];
            LCRNG_SetSeed(rnd);

            for (j = 0; j < dto->trainer[battler].header.trainerType; j++) {
                rnd = LCRNG_Next();
            }

            rnd = (rnd << 8) + genderMod;
            ivs = trmon[i].ivScale * MAX_IVS_SINGLE_STAT / MAX_IV_SCALE;

            Pokemon_InitWith(mon, TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, trmon[i].level), trmon[i].level, ivs, TRUE, rnd, OTID_NOT_SHINY, 0);
            Pokemon_SetBallSeal(trmon[i].cbSeal, mon, heapID);
            Pokemon_SetValue(mon, MON_DATA_FORM, &form);
            Party_AddPokemon(dto->parties[battler], mon);
        }

        break;
    }

    case TRDATATYPE_WITH_MOVES: {
        TrainerMonWithMoves *trmon = (TrainerMonWithMoves *)buf;
        for (i = 0; i < dto->trainer[battler].header.partySize; i++) {
            u16 species = trmon[i].species & 0x3FF;
            u8 form = (trmon[i].species & 0xFC00) >> TRAINER_MON_FORM_SHIFT;

            rnd = trmon[i].ivScale + trmon[i].level + species + dto->trainerIDs[battler];
            LCRNG_SetSeed(rnd);

            for (j = 0; j < dto->trainer[battler].header.trainerType; j++) {
                rnd = LCRNG_Next();
            }

            rnd = (rnd << 8) + genderMod;
            ivs = trmon[i].ivScale * MAX_IVS_SINGLE_STAT / MAX_IV_SCALE;

            Pokemon_InitWith(mon, TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, trmon[i].level), trmon[i].level, ivs, TRUE, rnd, OTID_NOT_SHINY, 0);

            for (j = 0; j < 4 && TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, trmon[i].level) == species; j++) {
                Pokemon_SetMoveSlot(mon, trmon[i].moves[j], j);
            }

            Pokemon_SetBallSeal(trmon[i].cbSeal, mon, heapID);
            Pokemon_SetValue(mon, MON_DATA_FORM, &form);
            Party_AddPokemon(dto->parties[battler], mon);
        }

        break;
    }

    case TRDATATYPE_WITH_ITEM: {
        TrainerMonWithItem *trmon = (TrainerMonWithItem *)buf;
        for (i = 0; i < dto->trainer[battler].header.partySize; i++) {
            u16 species = trmon[i].species & 0x3FF;
            u8 form = (trmon[i].species & 0xFC00) >> TRAINER_MON_FORM_SHIFT;

            rnd = trmon[i].ivScale + trmon[i].level + species + dto->trainerIDs[battler];
            LCRNG_SetSeed(rnd);

            for (j = 0; j < dto->trainer[battler].header.trainerType; j++) {
                rnd = LCRNG_Next();
            }

            rnd = (rnd << 8) + genderMod;
            ivs = trmon[i].ivScale * MAX_IVS_SINGLE_STAT / MAX_IV_SCALE;

            Pokemon_InitWith(mon, TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, trmon[i].level), trmon[i].level, ivs, TRUE, rnd, OTID_NOT_SHINY, 0);
            Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &trmon[i].item);
            Pokemon_SetBallSeal(trmon[i].cbSeal, mon, heapID);
            Pokemon_SetValue(mon, MON_DATA_FORM, &form);
            Party_AddPokemon(dto->parties[battler], mon);
        }

        break;
    }

    case TRDATATYPE_WITH_MOVES_AND_ITEM: {
        TrainerMonWithMovesAndItem *trmon = (TrainerMonWithMovesAndItem *)buf;
        for (i = 0; i < dto->trainer[battler].header.partySize; i++) {
            u16 species = trmon[i].species & 0x3FF;
            u8 form = (trmon[i].species & 0xFC00) >> TRAINER_MON_FORM_SHIFT;

            rnd = trmon[i].ivScale + trmon[i].level + species + dto->trainerIDs[battler];
            LCRNG_SetSeed(rnd);

            for (j = 0; j < dto->trainer[battler].header.trainerType; j++) {
                rnd = LCRNG_Next();
            }

            rnd = (rnd << 8) + genderMod;
            ivs = trmon[i].ivScale * MAX_IVS_SINGLE_STAT / MAX_IV_SCALE;

            Pokemon_InitWith(mon, TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, trmon[i].level), trmon[i].level, ivs, TRUE, rnd, OTID_NOT_SHINY, 0);
            Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &trmon[i].item);

            for (j = 0; j < 4 && TrainerData_PartySpecies(saveData, starterSave, dto->trainerIDs[battler], trainerClass, i, species, trmon[i].level) == species; j++) {
                Pokemon_SetMoveSlot(mon, trmon[i].moves[j], j);
            }

            Pokemon_SetBallSeal(trmon[i].cbSeal, mon, heapID);
            Pokemon_SetValue(mon, MON_DATA_FORM, &form);
            Party_AddPokemon(dto->parties[battler], mon);
        }

        break;
    }
    }

    Heap_Free(buf);
    Heap_Free(mon);
    LCRNG_SetSeed(oldSeed);
}
