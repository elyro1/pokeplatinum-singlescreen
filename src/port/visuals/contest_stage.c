#include "port/visuals/contest_stage.h"

#include <string.h>

#include "constants/charcode.h"

#include "overlay017/ov17_0223F118.h"
#include "port/debug/autoplay_test.h"

#include "message_util.h"
#include "move_table.h"
#include "touch_screen.h"
#include "unk_02094EDC.h"

enum {
    GRID_X = 80,
    GRID_Y = 64,
    GRID_WIDTH = 176,
    GRID_HEIGHT = 80,
};

static int HoveredChoice(const ContestPointer *pointer, BOOL judges)
{
    int x = pointer->x - GRID_X;
    int y = pointer->y - GRID_Y;
    if (!pointer->mouse || x < 0 || y < 0 || y >= GRID_HEIGHT) {
        return TOUCHSCREEN_INPUT_NONE;
    }
    if (judges) {
        return y >= 52 ? 3 : x * 3 / GRID_WIDTH;
    }
    return x / 88 + 2 * (y / 40);
}

int ContestActing_Hit(ContestActingUI *ui, BOOL judges, s8 *row, s8 *column)
{
    ContestUI_ReadPointer(&ui->pointer);
    int hover = HoveredChoice(&ui->pointer, judges);
    if (!ui->visible || hover == TOUCHSCREEN_INPUT_NONE) {
        return TOUCHSCREEN_INPUT_NONE;
    }
    // Keep the native selection in sync when switching back to buttons.
    *row = hover / (judges ? 3 : 2);
    if (!judges || hover != 3) {
        *column = hover % (judges ? 3 : 2);
    }
    return ui->pointer.pressed ? hover : TOUCHSCREEN_INPUT_NONE;
}

// Keep the left standings and the judges above the stage visible. BG1 tiles
// 768..847 belong to the announcer, so the two windows straddle that range.
static void OpenGrid(ContestActingUI *ui, UnkStruct_ov17_0223F88C *view)
{
    BgConfig *bg = view->unk_24;
    u16 *map = Bg_GetTilemapBuffer(bg, BG_LAYER_MAIN_1);
    for (int i = 0; i < 16; i++) {
        memcpy(ui->savedTiles[i], map + (8 + i) * 32 + 10, sizeof(ui->savedTiles[i]));
    }
    memcpy(ui->savedPalette, PaletteData_GetUnfadedBuffer(view->unk_50, PLTTBUF_MAIN_BG) + 15 * 16, sizeof(ui->savedPalette));
    ContestUI_LoadPalette(view->unk_50);
    Window_Add(bg, &ui->grid, BG_LAYER_MAIN_1, 10, 8, 22, 10, 15, 512);
    Window_Add(bg, &ui->description, BG_LAYER_MAIN_1, 10, 18, 22, 6, 15, 880);
    ui->visible = TRUE;
}

void ContestActing_Close(ContestActingUI *ui, UnkStruct_ov17_0223F88C *view)
{
    if (!ui->visible) {
        return;
    }
    ContestUI_HidePointer();
    Window_Remove(&ui->grid);
    Window_Remove(&ui->description);
    u16 *map = Bg_GetTilemapBuffer(view->unk_24, BG_LAYER_MAIN_1);
    for (int i = 0; i < 16; i++) {
        memcpy(map + (8 + i) * 32 + 10, ui->savedTiles[i], sizeof(ui->savedTiles[i]));
    }
    Bg_ScheduleTilemapTransfer(view->unk_24, BG_LAYER_MAIN_1);
    PaletteData_LoadBuffer(view->unk_50, ui->savedPalette, PLTTBUF_MAIN_BG, PLTT_DEST(15), sizeof(ui->savedPalette));
    ui->visible = FALSE;
}

static void DrawMoves(ContestActingUI *ui, UnkStruct_ov17_0223F88C *view, int disabled)
{
    static const char *const types[] = { "Cool", "Beauty", "Cute", "Smart", "Tough" };
    Pokemon *mon = view->unk_00->contestMons[view->unk_00->playerContestantID];
    for (int i = 0; i < LEARNED_MOVES_MAX; i++) {
        int x = (i % 2) * 88, y = (i / 2) * 40;
        int move = Pokemon_GetValue(mon, MON_DATA_MOVE1 + i, NULL);
        ContestUI_Button(&ui->grid, x, y, 88, 40, i == ui->selection);
        if (!move) {
            continue;
        }
        int effect = MoveTable_LoadParam(move, MOVEATTRIBUTE_CONTEST_EFFECT);
        int type = MoveTable_LoadParam(move, MOVEATTRIBUTE_CONTEST_TYPE);
        String *name = MessageUtil_MoveName(move, HEAP_ID_21);
        ContestUI_Print(&ui->grid, name, x + 3, y + 3, 82, i == disabled ? 6 : 1);
        String_Free(name);
        if (i == disabled) {
            ContestUI_Label(&ui->grid, "Used", x, y + 19, 88, 13);
        } else {
            ContestUI_Label(&ui->grid, types[type], x + 3, y + 19, 48, 8 + type);
            String *hearts = String_Init(4, HEAP_ID_21);
            String_AppendChar(hearts, CHAR_HEART);
            String_AppendChar(hearts, CHAR_0 + MATH_IAbs(sub_02095734(effect)) / POINTS_PER_APPEAL_HEART);
            ContestUI_Print(&ui->grid, hearts, x + 51, y + 19, 32, 8);
            String_Free(hearts);
        }
        if (i == ui->selection) {
            u32 lines[2];
            Contest_LoadTwoLineContestEffectMessages(effect, &lines[0], &lines[1]);
            for (int j = 0; j < 2; j++) {
                String *line = MessageLoader_GetNewString(view->contestEffectMessages, lines[j]);
                ContestUI_Print(&ui->description, line, 0, 7 + j * 16, GRID_WIDTH, 1);
                String_Free(line);
            }
        }
    }
}

static void DrawJudges(ContestActingUI *ui, UnkStruct_ov17_0223F88C *view, UnkStruct_ov17_022472F8 *round)
{
    for (int i = 0; i < CONTEST_NUM_JUDGES; i++) {
        int x = i * GRID_WIDTH / 3;
        ContestUI_Button(&ui->grid, x, 0, 58, 52, ui->selection == i);
        String *name = Contest_GetJudgeName(view->unk_00->unk_C0[i].judgeNameMessageID, HEAP_ID_21);
        ContestUI_Print(&ui->grid, name, x, 8, 58, i == view->unk_00->unk_10E ? 4 : 1);
        String_Free(name);
        for (int j = 0; j < 5; j++) {
            Window_FillRectWithColor(&ui->grid, j < round->unk_22[i] / 10 ? 8 : 6, x + 7 + j * 9, 31, 7, 9);
        }
    }
    ContestUI_Button(&ui->grid, 0, 52, GRID_WIDTH, 28, ui->selection == 3);
    ContestUI_Label(&ui->grid, "Back", 0, 58, GRID_WIDTH, 1);
    ContestUI_Label(&ui->description, "Choose a Judge", 0, 15, GRID_WIDTH, 4);
}

void ContestActing_Draw(ContestActingUI *ui, UnkStruct_ov17_0223F88C *view, UnkStruct_ov17_022472F8 *round, BOOL judges, int selection, int disabled)
{
    AutoplayTest_UI("contest_acting", judges, selection, round->unk_00);
    if (ui->visible && ui->selection == selection) {
        return;
    }
    if (!ui->visible) {
        OpenGrid(ui, view);
    }
    ui->selection = selection;
    Window_FillTilemap(&ui->grid, 2);
    Window_FillTilemap(&ui->description, 14);
    if (judges) {
        DrawJudges(ui, view, round);
    } else {
        DrawMoves(ui, view, disabled);
    }
    Window_ScheduleCopyToVRAM(&ui->grid);
    Window_ScheduleCopyToVRAM(&ui->description);
}

// Native direction IDs are jump, front, left, right.
static const int sPadOrder[] = { 2, 0, 1, 3 };

int ContestDance_Hit(const ContestDanceUI *ui)
{
    if (ui->pointer.pressed && ui->pointer.y < 16) {
        return sPadOrder[ui->pointer.x / 64];
    }
    return TOUCHSCREEN_INPUT_NONE;
}

void ContestDance_Draw(ContestDanceUI *ui, BgConfig *bg, BOOL accepting, BOOL finished)
{
    static const char *const labels[] = { "Y Left", "X Jump", "B Front", "A Right" };
    static const u8 colors[] = { 11, 8, 9, 12 };

    if (finished) {
        if (ui->visible) {
            ContestUI_HidePointer();
            Window_ClearAndScheduleCopyToVRAM(&ui->pads);
            Window_Remove(&ui->pads);
            ui->visible = FALSE;
        }
        return;
    }
    ContestUI_ReadPointer(&ui->pointer);
    int highlight = ui->flash ? ui->step : -1;
    if (ui->flash) {
        ui->flash--;
    }
    AutoplayTest_UI("contest_dance", accepting, highlight, ui->flash);
    if (!ui->visible) {
        Window_Add(bg, &ui->pads, BG_LAYER_MAIN_1, 0, 0, 32, 2, 15, 160);
        ui->visible = TRUE;
    } else if (ui->accepting == accepting && ui->highlight == highlight) {
        return;
    }
    ui->accepting = accepting;
    ui->highlight = highlight;
    Window_FillTilemap(&ui->pads, 2);
    for (int i = 0; i < NELEMS(sPadOrder); i++) {
        int x = i * 64;
        BOOL active = highlight == sPadOrder[i];
        Window_FillRectWithColor(&ui->pads, active ? 7 : 3, x + 1, 0, 62, 16);
        Window_FillRectWithColor(&ui->pads, active || accepting ? colors[i] : 6, x + 1, 15, 62, 1);
        int labelColor = accepting ? colors[i] : 13;
        ContestUI_Label(&ui->pads, labels[i], x, 0, 64, active ? 1 : labelColor);
    }
    Window_ScheduleCopyToVRAM(&ui->pads);
}
