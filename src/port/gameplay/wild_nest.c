#include "port/gameplay/wild_nest.h"

#include <stdlib.h>

#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_herds.h"

enum WildNestMaterial WildNest_Material(int species, BOOL raisingYoung)
{
    switch (WildBehavior_Get(species).line) {
    case SPECIES_STARLY:
    case SPECIES_PIDGEY:
    case SPECIES_SPEAROW:
    case SPECIES_TAILLOW:
    case SPECIES_WINGULL:
    case SPECIES_HOOTHOOT:
    case SPECIES_MURKROW:
    case SPECIES_CHATOT:
    case SPECIES_SWABLU:
        return WILD_NEST_TWIGS;
    case SPECIES_BIDOOF:
        return raisingYoung ? WILD_NEST_TWIGS : WILD_NEST_NONE;
    default:
        return raisingYoung ? WILD_NEST_GRASS : WILD_NEST_NONE;
    }
}

BOOL WildNest_Busy(const WildNest *nest)
{
    return nest->material && nest->phase != WILD_NEST_AWAY;
}

BOOL WildNest_Near(const WildNest *nest, int x, int z)
{
    return nest->layers && abs(x - nest->x) + abs(z - nest->z) <= 2;
}

void WildNest_Recall(WildNest *nest)
{
    if (nest->material) {
        nest->berry = 0;
        nest->phase = WILD_NEST_RETURN;
        nest->ticks = 0;
        nest->blocked = 0;
    }
}

// Take turns in herd order, skipping youngsters that are away or unavailable.
int WildNest_FeedPriority(const WildNest *nest, int rank, int x, int z)
{
    if (!nest->berry || nest->phase != WILD_NEST_REST || !WildNest_Near(nest, x, z)) {
        return 0;
    }
    return (rank > nest->lastFed ? 2 : 1) * WILD_HERD_MAX - rank;
}

void WildNest_Fed(WildNest *nest, int rank, int multiplier)
{
    nest->lastFed = rank;
    nest->berry = 0;
    nest->ticks = 42 * multiplier;
    nest->feedTicks = 24 * 30 * multiplier;
}

enum WildNestAction WildNest_Advance(WildNest *nest, BOOL home, int multiplier)
{
    if (!nest->material) {
        return NEST_FREE;
    }
    if (nest->ticks && --nest->ticks) {
        return nest->phase == WILD_NEST_AWAY ? NEST_FREE : NEST_WAIT;
    }
    switch (nest->phase) {
    case WILD_NEST_FETCH:
        if (home) {
            return NEST_STEP_OUT;
        }
        nest->phase = WILD_NEST_GATHER;
        nest->ticks = 18 * multiplier;
        return NEST_COLLECT;
    case WILD_NEST_GATHER:
        nest->phase = WILD_NEST_CARRY;
        return NEST_STEP_HOME;
    case WILD_NEST_CARRY:
        if (!home) {
            return NEST_STEP_HOME;
        }
        nest->phase = WILD_NEST_WEAVE;
        nest->ticks = 18 * multiplier;
        return NEST_PLACE;
    case WILD_NEST_WEAVE:
        if (home) {
            nest->layers++;
        }
        break;
    case WILD_NEST_REST:
        nest->berry = 0; // No youngster was free to take it.
        nest->phase = WILD_NEST_AWAY;
        nest->ticks = 6 * 30 * multiplier;
        return NEST_STEP_OUT;
    case WILD_NEST_AWAY:
        nest->phase = WILD_NEST_RETURN;
        break;
    case WILD_NEST_RETURN:
        break;
    }
    if (!home) {
        return NEST_STEP_HOME;
    }
    if (nest->layers < WILD_NEST_LAYERS) {
        nest->phase = WILD_NEST_FETCH;
        nest->ticks = 10 * multiplier;
        return NEST_WAIT;
    }
    nest->phase = WILD_NEST_REST;
    nest->ticks = (nest->berry ? 5 * 30 : 42) * multiplier;
    return NEST_SETTLE;
}
