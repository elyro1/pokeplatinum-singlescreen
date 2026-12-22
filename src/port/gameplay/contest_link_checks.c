#include "port/gameplay/contest_link_checks.h"

#include <nitro.h>

#include "constants/contests.h"
#include "constants/moves.h"

#include "overlay017/ov17_0223DAD0.h"
#include "overlay017/struct_ov17_02243C80.h"
#include "overlay017/struct_ov17_02244BB0.h"
#include "overlay017/struct_ov17_02246F24_sub1.h"
#include "overlay017/struct_ov17_022472F8.h"
#include "overlay017/struct_ov17_02249260.h"
#include "overlay017/struct_ov17_0223F03C.h"
#include "overlay017/struct_ov17_0224DF54.h"
#include "overlay017/struct_ov17_0224FCA0_sub1.h"
#include "overlay017/struct_ov17_0224FCA0_sub2.h"

enum {
    ROUND_VISUAL,
    ROUND_DANCE,
    ROUND_ACTING,
    ROUND_RESULTS,
    ROUND_COUNT,
};

#define ROUND_MAX_STEPS 22
#define ROUND_MAX_BITS  32

// State each step carries, in the order of the rounds' step tables.
static const u16 sStateSizes[ROUND_COUNT][ROUND_MAX_STEPS] = {
    [ROUND_VISUAL] = {
        [2 ... 7] = sizeof(UnkStruct_ov17_02249260),
        [10 ... 14] = sizeof(UnkStruct_ov17_02249260),
        [16] = sizeof(UnkStruct_ov17_02249260),
    },
    [ROUND_DANCE] = {
        [4] = sizeof(UnkStruct_ov17_0223F03C),
        [5 ... 9] = sizeof(UnkStruct_ov17_0224DF54_sub2),
        [10] = sizeof(UnkStruct_ov17_0224DF54_sub1),
        [11 ... 12] = sizeof(UnkStruct_ov17_0224DF54_sub2),
    },
    [ROUND_ACTING] = {
        [3 ... 7] = sizeof(UnkStruct_ov17_02246F24_sub1),
        [9 ... 18] = sizeof(UnkStruct_ov17_02246F24_sub1),
        [19] = sizeof(UnkStruct_ov17_022472F8),
        [20 ... 21] = sizeof(UnkStruct_ov17_02246F24_sub1),
    },
    [ROUND_RESULTS] = {
        [1] = sizeof(UnkStruct_ov17_0224FCA0_sub1),
        [5] = sizeof(UnkStruct_ov17_0224FCA0_sub2),
        [6] = sizeof(UnkStruct_ov17_0224FCA0_sub1),
        [7 ... 9] = sizeof(UnkStruct_ov17_0224FCA0_sub2),
    },
};

static const u8 sStepCounts[ROUND_COUNT] = { 17, 13, 22, 11 };

static BOOL IsContestantOrder(const u8 *order)
{
    u32 seen = 0;

    for (int i = 0; i < CONTEST_NUM_PARTICIPANTS; i++) {
        if (order[i] >= CONTEST_NUM_PARTICIPANTS) {
            return FALSE;
        }

        seen |= 1 << order[i];
    }

    return seen == (1 << CONTEST_NUM_PARTICIPANTS) - 1;
}

static BOOL IsValidVisualState(int step, const UnkStruct_ov17_02249260 *state)
{
    if (step == 16 && state->unk_10 != 1765) { // the only sound effect the host asks for
        return FALSE;
    }

    return state->unk_00 < CONTEST_NUM_PARTICIPANTS && state->unk_03.contestantID < CONTEST_NUM_PARTICIPANTS;
}

static BOOL IsValidDanceState(const UnkStruct_ov17_0224DF54 *dance, int step, const UnkStruct_ov17_0224DF54_sub2 *state)
{
    if (state->unk_00 >= CONTEST_NUM_PARTICIPANTS || state->unk_30.contestantID >= CONTEST_NUM_PARTICIPANTS) {
        return FALSE;
    }

    // Before these steps the host has picked the dancing order.
    if (step >= 5 && step <= 7 && !IsContestantOrder(state->unk_02)) {
        return FALSE;
    }

    // These steps move sprites in time with the song from step 10.
    if (step == 5 || step == 6 || step == 11) {
        return dance->unk_A3C.unk_18 != 0
            && state->unk_08 == dance->unk_A3C.unk_18
            && state->unk_0C == dance->unk_A3C.unk_1C
            && ContestDance_IsSong(&state->unk_24, &dance->unk_A3C);
    }

    return TRUE;
}

static BOOL AreValidActingArgs(const UnkStruct_ov17_022449B8 *args)
{
    return args->unk_00 < CONTEST_NUM_PARTICIPANTS
        && args->unk_01 < CONTEST_NUM_PARTICIPANTS
        && args->moveID < MAX_MOVES
        && args->judgeID < CONTEST_NUM_JUDGES;
}

static BOOL IsValidActingState(int step, const UnkStruct_ov17_02246F24_sub1 *state)
{
    if (state->contestantID >= CONTEST_NUM_PARTICIPANTS
        || state->unk_01 >= CONTEST_NUM_PARTICIPANTS
        || state->unk_02 >= CONTEST_NUM_JUDGES
        || state->unk_03 > 3
        || state->unk_D6_val1.unk_00 >= CONTEST_NUM_JUDGES
        || !AreValidActingArgs(&state->unk_C6.unk_00)
        || !AreValidActingArgs(&state->unk_C6.unk_06)) {
        return FALSE;
    }

    for (int i = 0; i < CONTEST_NUM_PARTICIPANTS; i++) {
        const UnkStruct_ov17_022444BC *turn = &state->unk_10.unk_00[i];

        if (turn->moveID >= MAX_MOVES || turn->unk_03 >= CONTEST_NUM_JUDGES || !AreValidActingArgs(&turn->unk_0C)) {
            return FALSE;
        }

        // CONTEST_NUM_PARTICIPANTS ends the list, which has at least one entry when it's used.
        if (state->unk_D6_val1.unk_01[i] > CONTEST_NUM_PARTICIPANTS) {
            return FALSE;
        }
    }

    return step != 16 || state->unk_D6_val1.unk_01[0] < CONTEST_NUM_PARTICIPANTS;
}

static BOOL IsValidActingTurn(const UnkStruct_ov17_022472F8 *turn)
{
    if (!IsContestantOrder(turn->unk_01)) {
        return FALSE;
    }

    for (int i = 0; i < CONTEST_NUM_PARTICIPANTS; i++) {
        if (turn->moveIDs[i] >= MAX_MOVES || turn->unk_0E[i] >= CONTEST_NUM_JUDGES) {
            return FALSE;
        }
    }

    return TRUE;
}

static BOOL IsValidScore(const UnkStruct_ov17_0224FCA0_sub1 *score)
{
    for (int i = 0; i < CONTEST_NUM_PARTICIPANTS; i++) {
        if (score->unk_00[i].contestPlacement >= CONTEST_NUM_PARTICIPANTS) {
            return FALSE;
        }
    }

    return IsContestantOrder(score->unk_30);
}

static BOOL IsValidResult(int step, const UnkStruct_ov17_0224FCA0_sub2 *result)
{
    if (step == 7 && !IsContestantOrder(result->unk_03)) {
        return FALSE;
    }

    return result->winningContestantID < CONTEST_NUM_PARTICIPANTS
        && result->unk_08.contestantID < CONTEST_NUM_PARTICIPANTS
        && result->unk_07 <= 2;
}

BOOL ContestLink_IsValidRoundPacket(const Contest *contest, int netId, const void *packet, int size)
{
    const UnkStruct_ov17_02243C80 *header = packet;
    const void *state = header + 1;
    int stateSize = size - (int)sizeof(*header);
    int round = contest->unk_154;

    if (stateSize < 0 || header->unk_00 != size || round >= ROUND_COUNT || netId >= CONTEST_NUM_PARTICIPANTS) {
        return FALSE;
    }

    int step = header->unk_02;

    if (step >= sStepCounts[round] || header->unk_05 >= ROUND_MAX_BITS || header->unk_06 > 1) {
        return FALSE;
    }

    if (header->unk_06 == 1) { // a player reports a step as done
        if (round == ROUND_ACTING && step == 8) {
            const UnkStruct_ov17_02244BB0 *choice = state;
            return stateSize == sizeof(*choice) && choice->unk_00 < MAX_MOVES && choice->unk_02 < CONTEST_NUM_JUDGES;
        }

        return stateSize == 0;
    }

    // Only the player elected at the start runs the round.
    if (netId != contest->unk_00.unk_10C || stateSize != sStateSizes[round][step]) {
        return FALSE;
    }

    if (stateSize == 0) {
        return TRUE;
    }

    switch (round) {
    case ROUND_VISUAL:
        return IsValidVisualState(step, state);
    case ROUND_DANCE:
        if (step == 4) {
            return IsContestantOrder(((const UnkStruct_ov17_0223F03C *)state)->unk_00);
        }

        if (step == 10) {
            const UnkStruct_ov17_0224DF54_sub1 *song = state;
            return IsContestantOrder(song->unk_00) && IsContestantOrder(song->unk_05) && ContestDance_IsSongState(song);
        }

        return IsValidDanceState(contest->unk_150, step, state);
    case ROUND_ACTING:
        return step == 19 ? IsValidActingTurn(state) : IsValidActingState(step, state);
    case ROUND_RESULTS:
        return stateSize == sizeof(UnkStruct_ov17_0224FCA0_sub1) ? IsValidScore(state) : IsValidResult(step, state);
    }

    return FALSE;
}
