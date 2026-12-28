// Battle divisions the DS let through with a divisor of 0. Compiled once per source file, see test_divide_by_zero.py.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(TEST_SCRIPT)
#include "../../src/battle/battle_script.c"

static u32 GyroBallPower(BattleContext *ctx, u32 attackerSpeed, u32 defenderSpeed)
{
    ctx->attacker = 0;
    ctx->defender = 1;
    ctx->monSpeedValues[0] = attackerSpeed;
    ctx->monSpeedValues[1] = defenderSpeed;
    BtlCmd_CalcGyroBallPower(NULL, ctx);
    return ctx->movePower;
}

int main(void)
{
    BattleContext *ctx = calloc(1, sizeof(BattleContext));

    assert(GyroBallPower(ctx, 100, 50) == 13);
    assert(GyroBallPower(ctx, 10, 200) == 150);
    assert(GyroBallPower(ctx, 0, 200) == 150);
    assert(GyroBallPower(ctx, 0, 3) == 76);
    assert(GyroBallPower(ctx, 0, 0) == 1);
    puts("Gyro Ball: ok");
}
#elif defined(TEST_CONTROLLER)
#include "../../src/battle/battle_controller.c"

static BattleSystem sSystem;
static u8 sMessage[0x1000];
static u16 sWriteIndex, sEndIndex;

u8 *BattleSystem_GetClientMessage(BattleSystem *battleSys) { return sMessage; }
u16 *BattleSystem_GetClientWriteIndex(BattleSystem *battleSys) { return &sWriteIndex; }
u16 *BattleSystem_GetClientEndIndex(BattleSystem *battleSys) { return &sEndIndex; }
u8 *BattleSystem_GetServerMessage(BattleSystem *battleSys) { abort(); }
u16 *BattleSystem_GetServerWriteIndex(BattleSystem *battleSys) { abort(); }
u16 *BattleSystem_GetServerEndIndex(BattleSystem *battleSys) { abort(); }
void BattleIO_EnqueueVal(BattleContext *battleCtx, int id, int battler, int val) { }
int CommSys_ConnectedCount(void) { return 1; }
void sub_0207A81C(BattleSystem *battleSys, int recipient, int battler, void *message, u8 size) { abort(); }

static int RecallPercent(BattleContext *ctx, int cachedHP, int curHP)
{
    RecallMsgMessage message;

    sWriteIndex = sEndIndex = 0;
    ctx->hpTemp = cachedHP;
    ctx->battleMons[1].curHP = curHP;
    BattleController_EmitRecallMessage(&sSystem, ctx, 0, 0);
    memcpy(&message, sMessage + sizeof(BattleMessageInfo), sizeof(message));
    return message.hpPercent;
}

int main(void)
{
    BattleContext *ctx = calloc(1, sizeof(BattleContext));

    assert(RecallPercent(ctx, 100, 40) == 60);
    // A double battle's first enemy has fainted without a replacement
    assert(RecallPercent(ctx, 0, 0) == 0);
    puts("Recall message: ok");
}
#elif defined(TEST_AI)
#include "../../src/battle/trainer_ai/trainer_ai.c"

static BOOL Jumps(BattleContext *ctx, void (*command)(BattleSystem *, BattleContext *), int curHP, int maxHP, int percent)
{
    u32 script[] = { 0, AI_BATTLER_DEFENDER_PARTNER, percent, 100 };

    ctx->aiScriptTemp = script;
    ctx->aiScriptCursor = 0;
    ctx->aiContext.defender = 0;
    ctx->battleMons[2].curHP = curHP;
    ctx->battleMons[2].maxHP = maxHP;
    command(NULL, ctx);
    return ctx->aiScriptCursor == 104;
}

int main(void)
{
    BattleContext *ctx = calloc(1, sizeof(BattleContext));

    assert(Jumps(ctx, AICmd_IfHPPercentEqualTo, 50, 100, 50));
    // A battler that was never there counts as fainted
    assert(Jumps(ctx, AICmd_IfHPPercentEqualTo, 0, 0, 0));
    assert(Jumps(ctx, AICmd_IfHPPercentLessThan, 0, 0, 30));
    assert(!Jumps(ctx, AICmd_IfHPPercentGreaterThan, 0, 0, 30));
    assert(!Jumps(ctx, AICmd_IfHPPercentNotEqualTo, 0, 0, 0));
    puts("AI HP checks: ok");
}
#elif defined(TEST_DAMAGE)
#include "../../src/battle/battle_lib.c"

u32 BattleSystem_GetBattleType(BattleSystem *battleSys) { return 0; }
int BattleSystem_GetMaxBattlers(BattleSystem *battleSys) { return 2; }
u8 BattleSystem_GetBattlerSide(BattleSystem *battleSys, int battler) { return battler & 1; }
u32 FlagIndex(int index) { return 1 << index; }
void ErrorHandling_AssertFail(void) { abort(); }
u16 Item_FileID(u16 item, enum ItemFileType type) { return 0; }
ItemData *ItemTable_Index(ItemData *itemTable, u16 index) { return NULL; }
s32 Item_Get(ItemData *itemData, enum ItemDataParam param) { return 0; }
u8 MoveTable_CalcMaxPP(u16 move, u8 ppUps) { abort(); }
void String_CopyChars(String *dst, const charcode_t *src) { abort(); }

static int Damage(BattleContext *ctx, int move, int moveClass, int effect, int defense, int stage)
{
    ctx->aiContext.moveTable[move].class = moveClass;
    ctx->aiContext.moveTable[move].effect = effect;
    ctx->battleMons[1].defense = ctx->battleMons[1].spDefense = defense;
    ctx->battleMons[1].statBoosts[BATTLE_STAT_DEFENSE] = ctx->battleMons[1].statBoosts[BATTLE_STAT_SP_DEFENSE] = stage;
    return BattleSystem_CalcMoveDamage(NULL, ctx, move, 0, 0, 100, TYPE_NORMAL, 0, 1, 1);
}

int main(void)
{
    BattleContext *ctx = calloc(1, sizeof(BattleContext));

    ctx->powerMul = 10;
    for (int i = 0; i < 2; i++) {
        ctx->battleMons[i].level = 50;
        ctx->battleMons[i].curHP = ctx->battleMons[i].maxHP = 100;
        ctx->battleMons[i].attack = ctx->battleMons[i].spAttack = 100;
        ctx->battleMons[i].type1 = ctx->battleMons[i].type2 = TYPE_WATER;
        for (int stat = 0; stat < BATTLE_STAT_MAX; stat++) {
            ctx->battleMons[i].statBoosts[stat] = DEFAULT_STAT_STAGE;
        }
    }

    // 100 * 100 * 22 / 100 / 50 + 2
    assert(Damage(ctx, MOVE_TACKLE, CLASS_PHYSICAL, 0, 100, DEFAULT_STAT_STAGE) == 46);
    // Explosion halves the Defense and -6 quarters it: 5 / 2 * 10 / 40 = 0, which hits as hard as 1 does
    int zero = Damage(ctx, MOVE_EXPLOSION, CLASS_PHYSICAL, BATTLE_EFFECT_HALVE_DEFENSE, 5, 0);
    int one = Damage(ctx, MOVE_EXPLOSION, CLASS_PHYSICAL, BATTLE_EFFECT_HALVE_DEFENSE, 8, 0);
    assert(zero == one && zero == 4402);
    assert(Damage(ctx, MOVE_SURF, CLASS_SPECIAL, 0, 3, 0) == 4402);
    puts("Damage: ok");
}
#endif
