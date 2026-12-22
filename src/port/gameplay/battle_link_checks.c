#include "port/gameplay/battle_link_checks.h"

#include <nitro.h>
#include <string.h>

#include "constants/battle/battle_controller.h"
#include "constants/battle/message_tags.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/pokemon.h"
#include "constants/sound.h"
#include "constants/species.h"
#include "generated/battle_message_tags.h"
#include "generated/battle_sub_animations.h"
#include "generated/game_records.h"
#include "generated/trainer_classes.h"

#include "struct_defs/battle_system.h"
#include "struct_defs/move_animation.h"

#include "battle/battle_context.h"
#include "battle/battle_controller_player.h"
#include "battle/battle_lib.h"
#include "battle/message_defs.h"
#include "battle/party_gauge.h"

#include "communication_system.h"

#define MAX_FORMS  32
#define MAX_DIGITS 10

// What a message's parameters are: 'p' a party member, 't' a battler's trainer, '-' only a text ID or a number.
static const char *const sMessageParams[] = {
    [TAG_NONE_SIDE_CONSCIOUS] = "t",
    [TAG_NICKNAME] = "p",
    [TAG_TRNAME] = "t",
    [TAG_NICKNAME_NICKNAME] = "pp",
    [TAG_NICKNAME_MOVE] = "p",
    [TAG_NICKNAME_ABILITY] = "p",
    [TAG_NICKNAME_STAT] = "p",
    [TAG_NICKNAME_TYPE] = "p",
    [TAG_NICKNAME_POKE] = "pp",
    [TAG_NICKNAME_ITEM] = "p",
    [TAG_NICKNAME_POFFIN] = "p",
    [TAG_NICKNAME_NUM] = "p",
    [TAG_NICKNAME_TRNAME] = "pt",
    [TAG_NICKNAME_BOX] = "p",
    [TAG_MOVE_SIDE] = "-t",
    [TAG_MOVE_NICKNAME] = "-p",
    [TAG_ABILITY_NICKNAME] = "-p",
    [TAG_TRNAME_TRNAME] = "tt",
    [TAG_TRNAME_NICKNAME] = "tp",
    [TAG_TRNAME_ITEM] = "t",
    [TAG_TRNAME_NUM] = "t",
    [TAG_TRCLASS_TRNAME] = "tt",
    [TAG_NICKNAME_NICKNAME_MOVE] = "pp",
    [TAG_NICKNAME_NICKNAME_ABILITY] = "pp",
    [TAG_NICKNAME_NICKNAME_ITEM] = "pp",
    [TAG_NICKNAME_MOVE_MOVE] = "p",
    [TAG_NICKNAME_MOVE_NUMBER] = "p",
    [TAG_NICKNAME_ABILITY_NICKNAME] = "p-p",
    [TAG_NICKNAME_ABILITY_MOVE] = "p",
    [TAG_NICKNAME_ABILITY_ITEM] = "p",
    [TAG_NICKNAME_ABILITY_STAT] = "p",
    [TAG_NICKNAME_ABILITY_TYPE] = "p",
    [TAG_NICKNAME_ABILITY_STATUS] = "p",
    [TAG_NICKNAME_ABILITY_NUMBER] = "p",
    [TAG_NICKNAME_ITEM_NICKNAME] = "p-p",
    [TAG_NICKNAME_ITEM_MOVE] = "p",
    [TAG_NICKNAME_ITEM_STAT] = "p",
    [TAG_NICKNAME_ITEM_STATUS] = "p",
    [TAG_NICKNAME_BOX_BOX] = "p",
    [TAG_ITEM_NICKNAME_FLAVOR] = "-p",
    [TAG_TRNAME_NICKNAME_NICKNAME] = "tpp",
    [TAG_TRCLASS_TRNAME_NICKNAME] = "ttp",
    [TAG_TRCLASS_TRNAME_ITEM] = "tt",
    [TAG_NICKNAME_ABILITY_NICKNAME_MOVE] = "p-p",
    [TAG_NICKNAME_ABILITY_NICKNAME_ABILITY] = "p-p",
    [TAG_NICKNAME_ABILITY_NICKNAME_STAT] = "p-p",
    [TAG_NICKNAME_ITEM_NICKNAME_ITEM] = "p-p",
    [TAG_TRNAME_NICKNAME_TRNAME_NICKNAME] = "tptp",
    [TAG_TRCLASS_TRNAME_NICKNAME_NICKNAME] = "ttpp",
    [TAG_TRCLASS_TRNAME_NICKNAME_TRNAME] = "ttpt",
    [TAG_TRCLASS_TRNAME_TRCLASS_TRNAME] = "tttt",
    [TAG_TRCLASS_TRNAME_NICKNAME_TRCLASS_TRNAME_NICKNAME] = "ttpttp",
};

static u8 sRunning[MAX_BATTLERS][BATTLE_COMMAND_CLEAR_MESSAGE_BOX + 1];
static BOOL sFadedOut;

void BattleLink_ResetCommands(void)
{
    memset(sRunning, 0, sizeof(sRunning));
    sFadedOut = FALSE;
}

void BattleLink_StartCommand(int battler, int command)
{
    sRunning[battler][command] = TRUE;
}

void BattleLink_FinishCommand(int battler, int command)
{
    if (battler < MAX_BATTLERS && command <= BATTLE_COMMAND_CLEAR_MESSAGE_BOX) {
        sRunning[battler][command] = FALSE;
    }

    if (command == BATTLE_COMMAND_FADE_OUT) {
        sFadedOut = TRUE;
    }
}

BOOL BattleLink_HasFadedOut(void)
{
    return sFadedOut;
}

static BOOL IsRunning(int battler, int command)
{
    if (command == BATTLE_COMMAND_SET_MOVE_ANIMATION) { // All battlers share the animation system.
        for (int i = 0; i < MAX_BATTLERS; i++) {
            if (sRunning[i][command]) {
                return TRUE;
            }
        }

        return FALSE;
    }

    return sRunning[battler][command];
}

BOOL BattleLink_IsValidMessage(BattleSystem *battleSys, const u8 *message, int size)
{
    BattleMessageInfo info;

    if (size <= (int)sizeof(info)) {
        return FALSE;
    }

    memcpy(&info, message, sizeof(info));
    message += sizeof(info);
    size -= sizeof(info);

    if (info.size != size || info.battler >= battleSys->maxBattlers) {
        return FALSE;
    }

    switch (info.recipient) {
    case COMM_RECIPIENT_SERVER:
        return size == sizeof(int);
    case COMM_RECIPIENT_CLIENT:
        return size <= DATA_BUF_SIZE && message[0] != BATTLE_COMMAND_NONE && message[0] <= BATTLE_COMMAND_CLEAR_MESSAGE_BOX;
    case COMM_RECIPIENT_QUEUE:
        return size == sizeof(CommandClearMsg) && message[0] != BATTLE_COMMAND_NONE && message[1] < MAX_LINK_BATTLERS;
    default:
        return FALSE;
    }
}

static BOOL AreMons(const u16 *species, const u8 *forms)
{
    for (int i = 0; i < MAX_BATTLERS; i++) {
        if (species[i] > MAX_SPECIES || forms[i] >= MAX_FORMS) {
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL AreMoves(const u16 *moves)
{
    for (int i = 0; i < LEARNED_MOVES_MAX; i++) {
        if (moves[i] >= MAX_MOVES) {
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL AreBelow(const u8 *values, int count, int limit)
{
    for (int i = 0; i < count; i++) {
        if (values[i] >= limit) {
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL IsHP(int curHP, int maxHP)
{
    return maxHP > 0 && maxHP <= 999 && curHP >= 0 && curHP <= maxHP;
}

static BOOL IsBattleMessage(BattleSystem *battleSys, const BattleMessage *msg)
{
    u32 tag = msg->tags & BATTLE_MESSAGE_TAGS;

    if (tag >= NELEMS(sMessageParams)) {
        return FALSE;
    }

    if ((msg->tags & TAG_SIDE_LOCAL_MESSAGE) && (u32)msg->battler >= battleSys->maxBattlers) {
        return FALSE;
    }

    if (tag == TAG_NUMBERS && (u32)msg->digits > MAX_DIGITS) {
        return FALSE;
    }

    const char *params = sMessageParams[tag] ? sMessageParams[tag] : "";

    for (int i = 0; params[i]; i++) {
        if (params[i] != '-' && (msg->params[i] & 0xFF) >= battleSys->maxBattlers) {
            return FALSE;
        }

        if (params[i] == 'p' && ((msg->params[i] & 0xFF00) >> 8) >= MAX_PARTY_SIZE) {
            return FALSE;
        }
    }

    return TRUE;
}

// Battler, input count and inputs, repeated.
static BOOL AreRecordedInputs(const u8 *inputs, int size, int maxSize)
{
    if (size > maxSize) {
        return FALSE;
    }

    for (int i = 0; i < size;) {
        if (i + 2 > size || inputs[i] >= MAX_BATTLERS || i + 2 + inputs[i + 1] > size) {
            return FALSE;
        }

        i += 2 + inputs[i + 1];
    }

    return TRUE;
}

BOOL BattleLink_IsValidCommand(BattleSystem *battleSys, BattlerData *battlerData)
{
    const void *data = battlerData->data;
    BOOL hasMon = battlerData->monSprite != NULL;
    BOOL hasTrainer = battlerData->managedSprite != NULL;
    BOOL hasHealthbox = battlerData->healthbox.mainSprite != NULL;

    if (battlerData->data[0] > BATTLE_COMMAND_CLEAR_MESSAGE_BOX || IsRunning(battlerData->battler, battlerData->data[0])) {
        return FALSE;
    }

    switch (battlerData->data[0]) {
    case BATTLE_COMMAND_SET_ENCOUNTER: {
        const MonEncounterMessage *message = data;
        return message->species <= MAX_SPECIES;
    }
    case BATTLE_COMMAND_SHOW_ENCOUNTER:
    case BATTLE_COMMAND_SHOW_POKEMON: {
        const MonShowMessage *message = data;
        return message->species <= MAX_SPECIES
            && (u32)message->cryModulation < POKECRY_POKEDEX + 1
            && (u32)message->selectedPartySlot < MAX_PARTY_SIZE
            && (u32)message->capturedBall <= ITEM_CHERISH_BALL
            && (battlerData->data[0] == BATTLE_COMMAND_SHOW_ENCOUNTER || AreMons(message->battleMonSpecies, message->battleMonFormNums));
    }
    case BATTLE_COMMAND_RETURN_POKEMON: {
        const MonReturnMessage *message = data;
        return hasMon && message->capturedBall <= ITEM_CHERISH_BALL && AreMons(message->battleMonSpecies, message->battleMonFormNums);
    }
    case BATTLE_COMMAND_DELETE_POKEMON:
    case BATTLE_COMMAND_FLICKER_BATTLER:
    case BATTLE_COMMAND_SET_MOSAIC:
    case BATTLE_COMMAND_SPRITE_TO_OAM:
    case BATTLE_COMMAND_OAM_TO_SPRITE:
        return hasMon;
    case BATTLE_COMMAND_SET_TRAINER_ENCOUNTER: {
        const TrainerEncounterMessage *message = data;
        return message->trainerType <= TRAINER_CLASS_CHAMPION_IRIS;
    }
    case BATTLE_COMMAND_THROW_TRAINER_BALL: {
        const TrainerThrowBallMessage *message = data;
        return hasTrainer && message->ballTypeIn <= ITEM_CHERISH_BALL && message->selectedPartySlot < MAX_PARTY_SIZE;
    }
    case BATTLE_COMMAND_SLIDE_TRAINER_OUT:
        return hasTrainer;
    case BATTLE_COMMAND_SLIDE_TRAINER_IN: {
        const TrainerSlideInMessage *message = data;
        return message->trainerType <= TRAINER_CLASS_CHAMPION_IRIS;
    }
    case BATTLE_COMMAND_SLIDE_HEALTHBOX_IN: {
        const HealthBoxData *message = data;
        return hasHealthbox && message->selectedPartySlot < MAX_PARTY_SIZE && message->level <= MAX_POKEMON_LEVEL && IsHP(message->curHP, message->maxHP);
    }
    case BATTLE_COMMAND_SLIDE_HEALTHBOX_OUT:
    case BATTLE_COMMAND_UPDATE_EXP_GAUGE:
    case BATTLE_COMMAND_PLAY_LEVEL_UP_ANIMATION:
    case BATTLE_COMMAND_SET_STATUS_ICON:
    case BATTLE_COMMAND_STOP_GAUGE_ANIMATION:
        return hasHealthbox;
    case BATTLE_COMMAND_SET_COMMAND_SELECTION: {
        const CommandSetMessage *message = data;
        return message->partySlot < MAX_PARTY_SIZE
            && AreMoves(message->moves)
            && AreBelow(message->ballStatus[0], sizeof(message->ballStatus), STOCK_STATUS_HAS_STATUS_CONDITION + 1)
            && message->ballStatusBattler <= STOCK_STATUS_HAS_STATUS_CONDITION;
    }
    case BATTLE_COMMAND_SHOW_MOVE_SELECT_MENU: {
        const MoveSelectMenuMessage *message = data;
        return message->partySlot < MAX_PARTY_SIZE && AreMoves(message->moves);
    }
    case BATTLE_COMMAND_SHOW_TARGET_SELECT_MENU: {
        const TargetSelectMenuMessage *message = data;

        for (int i = 0; i < battleSys->maxBattlers; i++) {
            if (message->targetMon[i].isPresent
                && (message->targetMon[i].partySlot >= MAX_PARTY_SIZE || message->targetMon[i].stockStatus > STOCK_STATUS_HAS_STATUS_CONDITION)) {
                return FALSE;
            }
        }

        return TRUE;
    }
    case BATTLE_COMMAND_SHOW_PARTY_MENU: {
        const PartyMenuMessage *message = data;
        return message->battler < battleSys->maxBattlers
            && message->doublesSelection <= MAX_PARTY_SIZE
            && AreBelow(message->selectedPartySlot, battleSys->maxBattlers, MAX_PARTY_SIZE + 1)
            && AreBelow(message->partyOrder[0], battleSys->maxBattlers * MAX_PARTY_SIZE, MAX_PARTY_SIZE);
    }
    case BATTLE_COMMAND_SHOW_YES_NO_MENU: {
        const YesNoMenuMessage *message = data;
        return (u32)message->move < MAX_MOVES && (message->nickname & 0xFF) < battleSys->maxBattlers && ((message->nickname & 0xFF00) >> 8) < MAX_PARTY_SIZE;
    }
    // A link battle has no items, wild Pokémon or new moves.
    case BATTLE_COMMAND_OPEN_CAPTURE_BALL:
    case BATTLE_COMMAND_SHOW_BAG_MENU:
    case BATTLE_COMMAND_FORGET_MOVE:
        return !(battleSys->battleType & BATTLE_TYPE_LINK);
    case BATTLE_COMMAND_PRINT_ATTACK_MESSAGE: {
        const AttackMsgMessage *message = data;
        return message->partySlot < MAX_PARTY_SIZE && message->move < MAX_MOVES;
    }
    case BATTLE_COMMAND_PRINT_MESSAGE:
        return IsBattleMessage(battleSys, data);
    case BATTLE_COMMAND_SET_ALERT_MESSAGE: {
        const AlertMsgMessage *message = data;
        return IsBattleMessage(battleSys, &message->msg);
    }
    case BATTLE_COMMAND_SET_MOVE_ANIMATION: {
        const MoveAnimation *message = data;

        if (message->attacker >= battleSys->maxBattlers || message->defender >= battleSys->maxBattlers) {
            return FALSE;
        }

        return message->move < MAX_MOVES
            && (u32)message->animMode <= 1
            && (u32)message->secondaryAnimID <= BATTLE_ANIMATION_DAMAGE_INGRAIN
            && message->terrain >= 0
            && AreMons(message->species, message->formNums)
            && battleSys->battlers[message->attacker]->monSprite != NULL
            && battleSys->battlers[message->defender]->monSprite != NULL;
    }
    case BATTLE_COMMAND_RESTORE_SPRITE:
    case BATTLE_COMMAND_REFRESH_SPRITE: {
        const MoveAnimation *message = data;
        return hasMon && AreMons(message->species, message->formNums);
    }
    case BATTLE_COMMAND_UPDATE_HP_GAUGE: {
        const HPGaugeUpdateMessage *message = data;
        return hasHealthbox && message->level <= MAX_POKEMON_LEVEL && IsHP(message->curHP, message->maxHP);
    }
    case BATTLE_COMMAND_REFRESH_HP_GAUGE: {
        const RefreshHPGaugeMessage *message = data;
        return hasHealthbox && message->partySlot < MAX_PARTY_SIZE && message->level <= MAX_POKEMON_LEVEL && IsHP(message->curHP, message->maxHP);
    }
    case BATTLE_COMMAND_PLAY_FAINTING_SEQUENCE: {
        const FaintingSequenceMessage *message = data;
        return hasMon && message->species <= MAX_SPECIES && message->form < MAX_FORMS && AreMons(message->monSpecies, message->monFormNums);
    }
    case BATTLE_COMMAND_TOGGLE_VANISH: {
        const ToggleVanishMessage *message = data;
        return hasMon && AreMons(message->species, message->formNum);
    }
    case BATTLE_COMMAND_PRINT_RECALL_MESSAGE:
    case BATTLE_COMMAND_PRINT_SEND_OUT_MESSAGE: {
        const SendOutMsgMessage *message = data;
        return message->partySlot < MAX_PARTY_SIZE;
    }
    case BATTLE_COMMAND_PRINT_LEAD_MON_MESSAGE: {
        const LeadMonMsgMessage *message = data;
        return AreBelow(message->partySlot, battleSys->maxBattlers, MAX_PARTY_SIZE);
    }
    case BATTLE_COMMAND_UPDATE_PARTY_MON: {
        const UpdatePartyMonMessage *message = data;
        return message->partySlot < MAX_PARTY_SIZE && message->heldItem < MAX_ITEMS && AreMoves(message->moves) && message->formNum < MAX_FORMS;
    }
    case BATTLE_COMMAND_CHANGE_WEATHER_FORM: {
        const MonChangeFormMessage *message = data;
        return hasMon && message->species <= MAX_SPECIES && message->formNum < MAX_FORMS;
    }
    case BATTLE_COMMAND_SHOW_BATTLE_START_PARTY_GAUGE:
    case BATTLE_COMMAND_SHOW_PARTY_GAUGE: {
        const PartyGaugeData *message = data;
        return AreBelow(message->status, MAX_PARTY_SIZE, STOCK_STATUS_HAS_STATUS_CONDITION + 1);
    }
    case BATTLE_COMMAND_INCREMENT_RECORD: {
        const RecordIncrementMessage *message = data;
        return message->record < MAX_RECORDS;
    }
    case BATTLE_COMMAND_PRINT_LINK_WAIT_MESSAGE:
    case BATTLE_COMMAND_PRINT_ESCAPE_MESSAGE:
    case BATTLE_COMMAND_PRINT_FORFEIT_MESSAGE: { // The three share a layout.
        const LinkWaitMsgMessage *message = data;
        return AreRecordedInputs(message->recordedInputs, message->recordedInputCount, sizeof(message->recordedInputs));
    }
    case BATTLE_COMMAND_SUBMIT_RESULT: {
        const ResultSubmitMessage *message = data;
        return AreRecordedInputs(message->recordedInputs, message->recordedInputCount, sizeof(message->recordedInputs));
    }
    default:
        return TRUE;
    }
}

BOOL BattleLink_IsValidInput(BattleSystem *battleSys, int battler, int max, BOOL canCancel)
{
    int input = battleSys->battleCtx->ioBuffer[battler][0];

    if (!(battleSys->battleType & BATTLE_TYPE_LINK) || input <= max || (canCancel && input == PLAYER_INPUT_CANCEL)) {
        return TRUE;
    }

    BattleIO_ClearBuffer(battleSys->battleCtx, battler);
    CommSys_RejectPacket();
    return FALSE;
}
