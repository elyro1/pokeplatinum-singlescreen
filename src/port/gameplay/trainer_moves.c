#include "port/gameplay/trainer_moves.h"

#include <string.h>

#include "constants/heap.h"
#include "constants/items.h"
#include "generated/move_battle_effects.h"
#include "generated/move_classes.h"
#include "generated/moves.h"

#include "item.h"
#include "move_table.h"
#include "pokemon.h"

#define TM_HM_COUNT  (ITEM_HM08 - ITEM_TM01 + 1)
#define LEARNSET_MAX 64

static BOOL IsUsefulAttack(int move)
{
    switch (MoveTable_LoadParam(move, MOVEATTRIBUTE_EFFECT)) {
    case BATTLE_EFFECT_HALVE_DEFENSE: // Explosion
    case BATTLE_EFFECT_RECOVER_DAMAGE_SLEEP:
    case BATTLE_EFFECT_DAMAGE_WHILE_ASLEEP:
    case BATTLE_EFFECT_CHARGE_TURN_HIGH_CRIT:
    case BATTLE_EFFECT_CHARGE_TURN_HIGH_CRIT_FLINCH:
    case BATTLE_EFFECT_CHARGE_TURN_DEF_UP:
    case BATTLE_EFFECT_SKIP_CHARGE_TURN_IN_SUN:
    case BATTLE_EFFECT_RECHARGE_AFTER:
    case BATTLE_EFFECT_HIT_IN_3_TURNS:
    case BATTLE_EFFECT_HIT_LAST_WHIFF_IF_HIT:
    case BATTLE_EFFECT_FLY:
    case BATTLE_EFFECT_BOUNCE:
    case BATTLE_EFFECT_DIG:
    case BATTLE_EFFECT_DIVE:
    case BATTLE_EFFECT_SHADOW_FORCE:
    case BATTLE_EFFECT_NATURAL_GIFT:
    case BATTLE_EFFECT_SPIT_UP:
    case BATTLE_EFFECT_FAIL_IF_NOT_USED_ALL_OTHER_MOVES:
    case BATTLE_EFFECT_ALWAYS_FLINCH_FIRST_TURN_ONLY:
        return FALSE;
    default:
        // A power of 1 stands for one that depends on something.
        return MoveTable_LoadParam(move, MOVEATTRIBUTE_CLASS) != CLASS_STATUS && MoveTable_LoadParam(move, MOVEATTRIBUTE_POWER) > 1;
    }
}

static BOOL HasMove(const u16 *moves, int count, int move)
{
    for (int i = 0; i < count; i++) {
        if (moves[i] == move) {
            return TRUE;
        }
    }
    return FALSE;
}

// What a Pokemon can learn, read once: it takes a file per value.
typedef struct Candidate {
    u16 move;
    u32 score; // 0 for one that isn't a useful attack
    u8 type;
} Candidate;

static u32 AttackScore(SpeciesData *species, int level, int move, u32 type)
{
    u32 power = MoveTable_LoadParam(move, MOVEATTRIBUTE_POWER);
    u32 accuracy = MoveTable_LoadParam(move, MOVEATTRIBUTE_ACCURACY);
    BOOL physical = MoveTable_LoadParam(move, MOVEATTRIBUTE_CLASS) == CLASS_PHYSICAL;

    // A TM shouldn't give a young Pokemon its strongest attack.
    if (!IsUsefulAttack(move) || power > 45u + level) {
        return 0;
    }
    u32 score = power * (accuracy == 0 ? 100 : accuracy) * SpeciesData_GetValue(species, physical ? SPECIES_DATA_BASE_ATK : SPECIES_DATA_BASE_SP_ATK);

    if (type == SpeciesData_GetValue(species, SPECIES_DATA_TYPE_1) || type == SpeciesData_GetValue(species, SPECIES_DATA_TYPE_2)) {
        score += score / 2;
    }
    return score;
}

static int LoadCandidates(u16 speciesID, int form, int level, Candidate *candidates)
{
    SpeciesData *species = SpeciesData_FromMonForm(speciesID, form, HEAP_ID_SYSTEM);
    u16 learnset[LEARNSET_MAX];
    int count = 0;

    Pokemon_LoadLevelUpMovesOf(speciesID, form, learnset);
    while (count < LEARNSET_MAX && learnset[count] != LEVEL_UP_MOVESET_TERMINATOR && learnset[count] >> 9 <= level) {
        candidates[count] = (Candidate) { .move = learnset[count] & 0x1FF };
        count++;
    }
    int learned = count;

    for (int i = 0; i < TM_HM_COUNT; i++) {
        if (SpeciesData_GetValue(species, SPECIES_DATA_TM_LEARNSET_MASK_1 + i / 32) >> i % 32 & 1) {
            candidates[count++] = (Candidate) { .move = Item_MoveForTMHM(ITEM_TM01 + i) };
        }
    }
    for (int i = 0; i < count; i++) {
        candidates[i].type = MoveTable_LoadParam(candidates[i].move, MOVEATTRIBUTE_TYPE);
        candidates[i].score = AttackScore(species, level, candidates[i].move, candidates[i].type);
    }
    SpeciesData_Free(species);
    // A move without a score is only taken if it was learned by leveling up.
    for (int i = count - 1; i >= learned; i--) {
        if (candidates[i].score == 0) {
            candidates[i] = candidates[--count];
        }
    }
    return count;
}

static BOOL HasAttackOfType(const u16 *moves, int count, u8 type)
{
    for (int i = 0; i < count; i++) {
        if (IsUsefulAttack(moves[i]) && MoveTable_LoadParam(moves[i], MOVEATTRIBUTE_TYPE) == type) {
            return TRUE;
        }
    }
    return FALSE;
}

void TrainerMoves_Pick(u16 species, int form, int level, u16 moves[LEARNED_MOVES_MAX])
{
    Candidate candidates[LEARNSET_MAX + TM_HM_COUNT];
    int total = LoadCandidates(species, form, level, candidates);

    memset(moves, 0, LEARNED_MOVES_MAX * sizeof(*moves));
    for (int count = 0; count < LEARNED_MOVES_MAX; count++) {
        u32 best = 0;

        for (int i = 0; i < total; i++) {
            // Another type is worth more than a stronger attack of the same one.
            u32 score = HasAttackOfType(moves, count, candidates[i].type) ? candidates[i].score / 4 : candidates[i].score;

            if (score > best && !HasMove(moves, count, candidates[i].move)) {
                best = score;
                moves[count] = candidates[i].move;
            }
        }
        // Without another attack, the newest move that isn't there yet
        for (int i = total - 1; i >= 0 && moves[count] == MOVE_NONE; i--) {
            if (!HasMove(moves, count, candidates[i].move)) {
                moves[count] = candidates[i].move;
            }
        }
        if (moves[count] == MOVE_NONE) {
            return;
        }
    }
}
