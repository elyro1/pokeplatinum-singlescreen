#include "overlay083/ov83_0223D150.h"

#include <nitro.h>
#include <string.h>

#include "constants/items.h"

#include "overlay083/ov83_0223B5A0.h"
#include "overlay083/ov83_0223D144.h"
#include "overlay083/ov83_0223D4CC.h"
#include "overlay083/ov83_0223F7F4.h"
#include "overlay083/struct_ov83_0223B784.h"
#include "overlay083/struct_ov83_0223D2E8.h"
#include "overlay083/struct_ov83_0223DB4C.h"
#include "overlay083/struct_ov83_0223DB4C_sub1.h"
#include "overlay083/struct_ov83_0223F88C.h"
#include "overlay083/struct_ov83_0223FCE8.h"
#include "overlay083/struct_ov83_022401AC.h"

#include "port/gameplay/link_checks.h"

#include "communication_information.h"
#include "communication_system.h"
#include "poffin.h"
#include "poffin_types.h"
#include "trainer_info.h"
#include "unk_02032798.h"

void ov83_0223D150(UnkStruct_ov83_0223B784 *param0, TrainerInfo *param1)
{
    int v0;
    int v1;

    if (param0->unk_1490 == 1) {
        param0->unk_1488 = CommSys_ConnectedCount();
    } else {
        param0->unk_1488 = 1;
    }

    param0->unk_148C = ov83_0223D4CC(ov83_0223D144(), ov83_0223D14C(), param0, param0->unk_1490, param0->heapID);
    memset(param0->unk_1494.unk_130, 4, sizeof(u8) * 4);

    if (param0->unk_1490 == 1) {
        v0 = 0;

        for (v1 = 0; v1 < 4; v1++) {
            param0->unk_1494.unk_134[v1] = CommInfo_TrainerInfo(v1);

            if (param0->unk_1494.unk_134[v1] != NULL) {
                param0->unk_1494.unk_130[v0] = v1;
                v0++;
            }
        }
    } else {
        param0->unk_1494.unk_130[0] = 0;
        param0->unk_1494.unk_134[0] = param1;
    }
}

#ifdef SDK_PORT
// The range the host's simulation can produce; these select sprites, sounds and table entries.
static BOOL IsValidStirState(const UnkStruct_ov83_0223FCE8 *state)
{
    return state->unk_0A <= 3640 && state->unk_0C <= 1 && state->unk_0D < 3 && state->unk_10 <= 31 && state->unk_11 <= 1 && state->unk_12 <= 2;
}

static BOOL IsBerry(u32 item)
{
    return item >= FIRST_BERRY_IDX && item <= LAST_BERRY_IDX;
}

static BOOL IsValidRecipe(const UnkStruct_ov83_0223DB4C *recipe, int players)
{
    int berries = 0;

    for (int i = 0; i < NELEMS(recipe->unk_00); i++) {
        if (recipe->unk_00[i].unk_00 != 0) {
            if (!IsBerry(recipe->unk_00[i].unk_00)) {
                return FALSE;
            }

            berries++;
        }
    }

    // Every player's berry gets a sprite.
    return berries >= players && IsValidStirState(&recipe->unk_10);
}
#endif

void ov83_0223D1EC(UnkStruct_ov83_0223B784 *param0)
{
#ifdef SDK_PORT
    CommCmd_ClearContext(param0);
#endif
    ov83_0223D558(param0->unk_148C);
    param0->unk_148C = NULL;
}

void ov83_0223D204(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;
    ov83_0223B774(v0, 3);
}

void ov83_0223D210(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;
    ov83_0223B77C(v0, 8);
}

void ov83_0223D21C(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;

    LINK_REJECT_UNLESS(IsValidRecipe(param2, v0->unk_1488));

    memcpy(&v0->unk_1494.unk_6C, param2, param1);
    v0->unk_1494.unk_90[0].unk_08 = v0->unk_1494.unk_6C.unk_10;
    ov83_0223B774(v0, 5);
}

void ov83_0223D258(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;
    int v1;
    int v2;

    if (ov83_0223D570(v0->unk_148C) == 0) {
        LINK_REJECT_UNLESS(param0 < 4 && IsBerry(((UnkStruct_ov83_0223DB4C_sub1 *)param2)->unk_00));

        memcpy(&v0->unk_1494.unk_114[param0], param2, param1);
        v0->unk_1494.unk_124[param0] = 1;
        v0->unk_1494.unk_34.unk_00[param0] = v0->unk_1494.unk_114[param0];
        v2 = 0;

        for (v1 = 0; v1 < 4; v1++) {
            if (v0->unk_1494.unk_124[v1] == 1) {
                v2++;
            }
        }

        if (v2 >= v0->unk_1488) {
            ov83_0223FF44(&v0->unk_34C, &v0->unk_1494.unk_34.unk_10, v0->unk_1488);
            ov83_0223D508(24, &v0->unk_1494.unk_34, ov83_0223D4B4(), v0->unk_148C);
        }
    }
}

void ov83_0223D2E8(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;
    UnkStruct_ov83_0223D2E8 *v1;
    UnkStruct_ov83_0223FCE8 *v2;
    BOOL v3;
    u8 v4;

    v1 = param2;
    v2 = &v1->unk_08;

    LINK_REJECT_UNLESS(param0 < 4 && IsValidStirState(v2));

    if ((v0->unk_1494.unk_90[param0].unk_08.unk_0E == 1) && (v2->unk_0E == 0) && (param0 == 0)) {
        v3 = 1;
        v4 = v0->unk_1494.unk_90[param0].unk_08.unk_0C;
    } else {
        v3 = 0;
    }

    memcpy(&v0->unk_1494.unk_90[param0], param2, param1);

    if (v3 == 1) {
        v0->unk_1494.unk_90[param0].unk_08.unk_0E = v3;
        v0->unk_1494.unk_90[param0].unk_08.unk_0C = v4;
    }

    v0->unk_1666++;
}

void ov83_0223D354(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;
    UnkStruct_ov83_0223FCE8 *v1;
    BOOL v2;
    u8 v3;

    v1 = param2;

    LINK_REJECT_UNLESS(param0 < 4 && IsValidStirState(v1));

    if ((v0->unk_1494.unk_90[param0].unk_08.unk_0E == 1) && (v1->unk_0E == 0)) {
        v2 = 1;
        v3 = v0->unk_1494.unk_90[param0].unk_08.unk_0C;
    } else {
        v2 = 0;
    }

    memcpy(&v0->unk_1494.unk_90[param0].unk_08, param2, param1);

    if (v2 == 1) {
        v0->unk_1494.unk_90[param0].unk_08.unk_0E = v2;
        v0->unk_1494.unk_90[param0].unk_08.unk_0C = v3;
    }
}

void ov83_0223D3A8(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;

    LINK_REJECT_UNLESS(param0 < 4);

    memcpy(&v0->unk_1494.unk_90[param0].unk_00, param2, param1);
    v0->unk_165C[param0]++;
}

void ov83_0223D3D8(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;

    LINK_REJECT_UNLESS(((UnkStruct_ov83_022401AC *)param2)->unk_0C < NUM_POFFIN_TYPES);

    memcpy(&v0->unk_1494.unk_58, param2, param1);
    ov83_0223B774(v0, 10);
}

void ov83_0223D3F8(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;

    // It arrives while the results are shown; the last screen frees the buffer.
    LINK_IGNORE_UNLESS(v0->unk_1494.unk_100 != NULL);
    LINK_REJECT_UNLESS(((Poffin *)param2)->inner.type < NUM_POFFIN_TYPES);

    memcpy(v0->unk_1494.unk_100, param2, param1);
}

void ov83_0223D410(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;

    memcpy(&v0->unk_1494.unk_145, param2, param1);
    ov83_0223B774(v0, 12);
}

void ov83_0223D430(int param0, int param1, void *param2, void *param3)
{
    UnkStruct_ov83_0223B784 *v0 = param3;
    int v1;
    int v2;
    u8 v3;

    if (ov83_0223D570(v0->unk_148C) == 0) {
        LINK_REJECT_UNLESS(param0 < 4);

        memcpy(&v0->unk_1494.unk_128[param0], param2, param1);
        v0->unk_1494.unk_12C[param0] = 1;

        v2 = 0;
        v3 = 1;

        for (v1 = 0; v1 < 4; v1++) {
            if (v0->unk_1494.unk_12C[v1] == 1) {
                v3 &= v0->unk_1494.unk_128[v1];
                v2++;
            }
        }

        if (v2 >= v0->unk_1488) {
            ov83_0223D508(29, &v3, ov83_0223D4B0(), v0->unk_148C);
        }
    }
}

int ov83_0223D4AC(void)
{
    return 0;
}

int ov83_0223D4B0(void)
{
    return 1;
}

int ov83_0223D4B4(void)
{
    return sizeof(UnkStruct_ov83_0223DB4C);
}

int ov83_0223D4B8(void)
{
    return sizeof(UnkStruct_ov83_0223DB4C_sub1);
}

int ov83_0223D4BC(void)
{
    return sizeof(UnkStruct_ov83_0223D2E8);
}

int ov83_0223D4C0(void)
{
    return sizeof(UnkStruct_ov83_022401AC);
}

int ov83_0223D4C4(void)
{
    return sizeof(UnkStruct_ov83_0223FCE8);
}

int ov83_0223D4C8(void)
{
    return sizeof(UnkStruct_ov83_0223F88C);
}
