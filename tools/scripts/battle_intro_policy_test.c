#include <assert.h>
#include <stdio.h>

#include "../../src/bwbattle/adapter/bw_battle_view.c"
#include "../../src/port/gameplay/battle_timing.c"

static SIM_Config_prj_type sConfig;
static u32 sType, sStatus;
SIM_Config_prj_type *SIM_Config_prj_GetConfig(void) { return &sConfig; }
u32 BattleSystem_GetBattleType(BattleSystem *sys) { return sType; }
u32 BattleSystem_GetBattleStatusMask(BattleSystem *sys) { return sStatus; }

static int sSafariThrows;
u32 FlagIndex(int index) { return 1u << index; }
void BwBattleView_SetIdleCamera(bool on) { }
void BwBattleView_StartSafariThrow(void) { sSafariThrows++; }

REGType16v s_reg_G2_BLDCNT, s_reg_G2_BLDALPHA;
void G2x_SetBlendAlpha_(u64 addr, int plane1, int plane2, int ev1, int ev2)
{
    reg_G2_BLDCNT = plane1 | (1 << 6) | (plane2 << 8);
    G2_ChangeBlendAlpha(ev1, ev2);
}

static void CheckTextbox(void)
{
    MoveAnimation move = { .move = MOVE_TACKLE };
    assert(!BwAdapter_WaitForMoveTextbox(&move));
    sActive = TRUE;
    BwAdapter_BlendTextbox(TRUE);
    u16 shown = reg_G2_BLDALPHA;
    assert(shown == (3 << 8 | 16));
    // The party gauge changes just the alpha weights during a send-out.
    G2_ChangeBlendAlpha(4, 12);
    BwAdapter_BlendTextbox(TRUE);
    assert(reg_G2_BLDALPHA == shown);

    for (int fps = 0; fps < 2; fps++) {
        for (int pacing = 0; pacing < BATTLE_PACING_COUNT; pacing++) {
            sConfig.enable60fps = fps;
            sConfig.battlePacing = pacing;
            BwAdapter_ShowTextbox();
            move.animMode = 1;
            assert(!BwAdapter_WaitForMoveTextbox(&move));
            move.animMode = 0;
            if (fps && pacing != BATTLE_PACING_SMOOTH) {
                assert(!BwAdapter_WaitForMoveTextbox(&move));
                BwAdapter_UpdateTextbox();
                assert(sTextboxFade == 0);
                continue;
            }
            int step = fps ? 1 : 2;
            for (int i = 0; i < BW_TEXTBOX_MIN_FRAMES; i += step) {
                assert(BwAdapter_WaitForMoveTextbox(&move));
                BwAdapter_UpdateTextbox();
                assert(sTextboxFade == 0);
            }
            for (int i = 0; i < BW_TEXTBOX_FADE_FRAMES; i += step) {
                assert(BwAdapter_WaitForMoveTextbox(&move));
                BwAdapter_UpdateTextbox();
                assert(sTextboxFade == i + step);
            }
            assert(!BwAdapter_WaitForMoveTextbox(&move));
            BwAdapter_BlendTextbox(TRUE);
            assert(reg_G2_BLDALPHA == (16 << 8));
            BwAdapter_ShowTextbox();
            for (int i = 0; i < BW_TEXTBOX_FADE_FRAMES; i += step) {
                BwAdapter_UpdateTextbox();
            }
            BwAdapter_BlendTextbox(TRUE);
            assert(reg_G2_BLDALPHA == shown);
        }
    }
    BwAdapter_BlendTextbox(FALSE);
    assert(!reg_G2_BLDCNT && !reg_G2_BLDALPHA);
    sActive = FALSE;
}

static void CheckCoastalArenas(void)
{
    u8 grass = BwAdapter_ArenaBackground(BACKGROUND_WATER, TERRAIN_GRASS);
    assert(grass == BW_BG_BEACH);
    assert(BwAdapter_ArenaBackground(BACKGROUND_WATER, TERRAIN_SAND) == BW_BG_BEACH);
    assert(BwAdapter_ArenaBackground(BACKGROUND_WATER, TERRAIN_PLAIN) == BW_BG_BEACH);
    assert(BwAdapter_ArenaBackground(BACKGROUND_WATER, TERRAIN_WATER) == 8);
    assert(BwAdapter_ArenaBackground(BACKGROUND_PLAIN, TERRAIN_GRASS) == 0);
    assert(BwAdapter_ArenaBackground(BACKGROUND_FOREST, TERRAIN_GRASS) == 6);

    sConfig.hdBattleArenas = TRUE;
    assert(BwAdapter_ArenaTerrain(grass, sBw2TerrainOfTerrain[TERRAIN_GRASS]) == sBw2TerrainOfTerrain[TERRAIN_SAND]);
    sConfig.hdBattleArenas = FALSE;
    assert(BwAdapter_ArenaTerrain(grass, sBw2TerrainOfTerrain[TERRAIN_GRASS]) == sBw2TerrainOfTerrain[TERRAIN_GRASS]);
}

static void CheckSafariTrainer(void)
{
    sType = BATTLE_TYPE_SAFARI;
    sActive = TRUE;
    for (int female = 0; female <= 1; female++) {
        sSetup.trainerClasses[BATTLER_PLAYER_1] = female;
        sStepCount = 0;
        BwAdapter_OnTrainerEncounter(NULL, BATTLER_PLAYER_1, female ? TRAINER_CLASS_PLAYER_FEMALE : TRAINER_CLASS_PLAYER_MALE);
        assert(sBattlers[BATTLER_PLAYER_1].bwTrainer);
        assert(sStepCount == 2 && sSteps[0].type == BW_STEP_SET_TRAINER);
        assert(sSteps[0].trainerPos == BW_TRAINER_POS_PLAYER && sSteps[0].trainerClass == female);
        assert(sSteps[0].platinumClass == -1 && sSteps[1].effect == BW_EFFECT_RESET_CAMERA);

        sStepCount = sSafariThrows = 0;
        BwAdapter_OnThrowTrainerBall(NULL, BATTLER_PLAYER_1, BTLSCR_THROW_SAFARI_BALL);
        BwAdapter_OnThrowTrainerBall(NULL, BATTLER_PLAYER_1, BTLSCR_THROW_SAFARI_ROCK);
        BwAdapter_OnThrowTrainerBall(NULL, BATTLER_PLAYER_1, BTLSCR_THROW_SAFARI_BAIT);
        assert(sSafariThrows == 3 && sStepCount == 0 && sPlayerThrowing);
        BwAdapter_OnCommandSelection(NULL, TRUE);
        assert(!sPlayerThrowing);
    }
    sType = BATTLE_TYPE_WILD_MON;
    BwAdapter_OnTrainerEncounter(NULL, BATTLER_PLAYER_1, TRAINER_CLASS_PLAYER_MALE);
    assert(sStepCount == 0);
    BwAdapter_OnThrowTrainerBall(NULL, BATTLER_PLAYER_1, BTLSCR_THROW_POKE_BALL);
    assert(sStepCount == 1 && sSteps[0].effect == BW_EFFECT_TO_PLAYER && sSafariThrows == 3);
}

int main(void)
{
    const u32 types[] = { 0, BATTLE_TYPE_DOUBLES, BATTLE_TYPE_DOUBLES | BATTLE_TYPE_TAG,
        BATTLE_TYPE_TRAINER, BATTLE_TYPE_TRAINER_DOUBLES,
        BATTLE_TYPE_TRAINER_DOUBLES | BATTLE_TYPE_2vs2 | BATTLE_TYPE_TAG,
        BATTLE_TYPE_TRAINER | BATTLE_TYPE_FRONTIER,
        BATTLE_TYPE_LINK, BATTLE_TYPE_TRAINER | BATTLE_TYPE_LINK,
        BATTLE_TYPE_SAFARI, BATTLE_TYPE_PAL_PARK, BATTLE_TYPE_CATCH_TUTORIAL };
    const u32 statuses[] = { 0, BATTLE_STATUS_RECORDED, BATTLE_STATUS_RECORDING,
        BATTLE_STATUS_FIRST_BATTLE, BATTLE_STATUS_GIRATINA };
    for (unsigned type = 0; type < NELEMS(types); type++) {
        for (unsigned status = 0; status < NELEMS(statuses); status++) {
            for (int fast = 0; fast < 2; fast++) {
                sType = types[type];
                sStatus = statuses[status];
                sConfig.fastWildBattleIntro = fast;
                assert(BwAdapter_ChooseFastIntro(NULL) == (fast && type < 3 && status == 0));
            }
        }
    }
    for (int pacing = 0; pacing < BATTLE_PACING_COUNT; pacing++) {
        for (int fps = 0; fps < 2; fps++) {
            sConfig.enable60fps = fps;
            sConfig.battlePacing = pacing;
            assert(BwAdapter_ViewFrames() == (fps ? pacing + 1 : 2));
            for (int active = 0; active < 2; active++) {
                BattleTiming_SetActive(active);
                for (unsigned type = 0; type < NELEMS(types); type++) {
                    sType = types[type];
                    BOOL overlap = active && fps && pacing != BATTLE_PACING_SMOOTH
                        && !(sType & BATTLE_TYPE_LINK);
                    assert(BwAdapter_ShouldOverlapSendOutCry(BW_EFFECT_PLAYER_SEND_OUT) == overlap);
                    assert(BwAdapter_ShouldOverlapSendOutCry(BW_EFFECT_TRAINER_SEND_OUT) == overlap);
                    assert(BwAdapter_ShouldOverlapSendOutCry(BW_EFFECT_SEND_OUT) == overlap);
                    assert(!BwAdapter_ShouldOverlapSendOutCry(BW_EFFECT_TRAINER_THROW));
                    assert(!BwAdapter_ShouldOverlapSendOutCry(BW_EFFECT_FAINT));
                }
            }
        }
    }
    CheckTextbox();
    puts("BW2 textbox: send-out opacity, move fade and message return passed at both frame rates and all pacing settings.");
    CheckCoastalArenas();
    puts("Coastal arenas: beach on land, open sea on water and inland backgrounds unchanged.");
    CheckSafariTrainer();
    puts("Safari trainer: both player sprites, all throws and command menu reset passed.");
    puts("Intro policy: 120 cases; eligible wild shortening, full trainer openings and special-battle exclusions passed.");
}
