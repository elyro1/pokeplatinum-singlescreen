#include "overlay017/ov17_02252CEC.h"

#include <nitro.h>
#include <string.h>

#include "constants/contests.h"

#include "overlay017/ov17_0224A0FC.h"
#include "overlay017/struct_ov17_02243C80.h"
#include "overlay017/struct_ov17_02246F24.h"
#include "overlay017/struct_ov17_02247A48.h"
#include "overlay017/struct_ov17_0224DF54.h"
#include "overlay017/struct_ov17_0224EDE0.h"
#include "overlay017/struct_ov17_0224F30C.h"
#include "overlay017/struct_ov17_0224FCA0.h"

#include "port/gameplay/contest_link_checks.h"
#include "port/gameplay/link_checks.h"

#include "contest.h"

void ov17_02252CEC(int param0, int param1, void *param2, void *param3)
{
    Contest *v0 = param3;
    UnkStruct_ov17_0224F30C *v1;

#ifdef SDK_PORT
    const UnkStruct_ov17_02243C80 *header = param2;

    // Reports of finished steps are for the host. The others may already be in another round.
    LINK_IGNORE_UNLESS(v0->unk_150 != NULL);
    LINK_REJECT_UNLESS(param1 >= (int)sizeof(*header) && param1 <= 512);
    LINK_IGNORE_UNLESS(header->unk_06 != 1 || v0->unk_00.playerContestantID == v0->unk_00.unk_10C);
    LINK_REJECT_UNLESS(ContestLink_IsValidRoundPacket(v0, param0, param2, param1));
#endif

    if (v0->unk_154 == 0) {
        UnkStruct_ov17_02247A48 *v2;
        v2 = v0->unk_150;
        v1 = &v2->unk_4F8;
    } else if (v0->unk_154 == 1) {
        UnkStruct_ov17_0224DF54 *v3;
        v3 = v0->unk_150;
        v1 = &v3->unk_109C;
    } else if (v0->unk_154 == 2) {
        UnkStruct_ov17_02246F24 *v4;
        v4 = v0->unk_150;
        v1 = &v4->unk_BF8;
    } else if (v0->unk_154 == 3) {
        UnkStruct_ov17_0224FCA0 *v5;
        v5 = v0->unk_150;
        v1 = &v5->unk_85C;
    } else {
        GF_ASSERT(FALSE);
        return;
    }

    GF_ASSERT(param1 <= 512);
    GF_ASSERT(v1->unk_A11[param0] == 0);

    MI_CpuCopy8(param2, v1->unk_210[param0], param1);
    v1->unk_A11[param0] = 1;
}

void ov17_02252D7C(int param0, int param1, void *param2, void *param3)
{
    Contest *v0 = param3;
    UnkStruct_ov17_0224DF54 *v1 = v0->unk_150;
    UnkStruct_ov17_0224EDE0 *v2 = param2;

    // Moves can still arrive after the dance is over, and count only once a song was picked.
    LINK_IGNORE_UNLESS(v0->unk_154 == 1 && v1 != NULL && v1->unk_A3C.unk_18 != 0);
    LINK_REJECT_UNLESS(v2->unk_02 < CONTEST_NUM_PARTICIPANTS && v2->unk_07 < CONTEST_NUM_PARTICIPANTS
        && v2->unk_03 >= 1 && v2->unk_03 <= 4 && v2->unk_04 <= 2);

    ov17_0224B20C(v1, v2);
}
