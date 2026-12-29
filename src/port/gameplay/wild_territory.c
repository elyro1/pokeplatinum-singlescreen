#include "port/gameplay/wild_territory.h"

#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"

#define MAX_RADIUS 3

int WildTerritory_Radius(int species)
{
    switch (species) {
    case SPECIES_BEEDRILL:
    case SPECIES_CRAWDAUNT:
    case SPECIES_FEAROW:
    case SPECIES_FLOATZEL:
    case SPECIES_GABITE:
    case SPECIES_HOUNDOOM:
    case SPECIES_LUXIO:
    case SPECIES_MIGHTYENA:
    case SPECIES_PINSIR:
    case SPECIES_PURUGLY:
    case SPECIES_SCYTHER:
    case SPECIES_SEVIPER:
    case SPECIES_SKUNTANK:
    case SPECIES_TOXICROAK:
    case SPECIES_VESPIQUEN:
    case SPECIES_ZANGOOSE:
        return 2;
    case SPECIES_ABOMASNOW:
    case SPECIES_DRAPION:
    case SPECIES_GARCHOMP:
    case SPECIES_GYARADOS:
    case SPECIES_HONCHKROW:
    case SPECIES_LUXRAY:
    case SPECIES_MAMOSWINE:
    case SPECIES_RHYDON:
    case SPECIES_RHYPERIOR:
    case SPECIES_STARAPTOR:
    case SPECIES_STEELIX:
    case SPECIES_URSARING:
        return 3;
    default:
        return 0;
    }
}

// Find the largest rectangle of connected habitat containing home. A narrow
// bank becomes an out-and-back patrol. Passing actors don't change the border.
WildTerritory WildTerritory_Plan(int x, int z, int radius, u32 personality, WildTerritoryTile open, void *user)
{
    WildTerritory best = { 0 };
    if (radius < 1 || radius > MAX_RADIUS) {
        return best;
    }
    int left[2 * MAX_RADIUS + 1], right[2 * MAX_RADIUS + 1];
    for (int i = 0; i <= 2 * radius; i++) {
        int row = z + i - radius;
        left[i] = x;
        right[i] = x;
        if (!open(user, x, row)) {
            left[i] = x + 1;
            continue;
        }
        while (left[i] > x - radius && open(user, left[i] - 1, row)) {
            left[i]--;
        }
        while (right[i] < x + radius && open(user, right[i] + 1, row)) {
            right[i]++;
        }
    }

    int bestSize = 2;
    for (int top = 0; top <= radius; top++) {
        int west = x - radius, east = x + radius;
        for (int bottom = top; bottom <= 2 * radius; bottom++) {
            if (left[bottom] > right[bottom]) {
                break;
            }
            if (west < left[bottom]) {
                west = left[bottom];
            }
            if (east > right[bottom]) {
                east = right[bottom];
            }
            int size = (east - west + 1) * (bottom - top + 1);
            if (bottom >= radius && size > bestSize) {
                bestSize = size;
                best = (WildTerritory) { west, z + top - radius, east, z + bottom - radius, personality & 3, (personality & 4) ? -1 : 1 };
            }
        }
    }
    return best;
}

BOOL WildTerritory_Contains(const WildTerritory *area, int x, int z)
{
    return area->turn && x >= area->left && x <= area->right && z >= area->top && z <= area->bottom;
}

void WildTerritory_Target(const WildTerritory *area, int *x, int *z)
{
    *x = area->corner == 1 || area->corner == 2 ? area->right : area->left;
    *z = area->corner >= 2 ? area->bottom : area->top;
}

void WildTerritory_Advance(WildTerritory *area)
{
    int x, z, nextX, nextZ;
    WildTerritory_Target(area, &x, &z);
    for (int i = 0; i < 2; i++) {
        area->corner = (area->corner + 4 + area->turn) % 4;
        WildTerritory_Target(area, &nextX, &nextZ);
        if (x != nextX || z != nextZ) {
            break;
        }
    }
}

enum WildActivityKind WildTerritory_Challenge(int guard, int visitor, int guardLevel, int visitorLevel, BOOL sameHerd)
{
    WildBehavior host = WildBehavior_Get(guard);
    WildBehavior guest = WildBehavior_Get(visitor);
    if (sameHerd || !WildTerritory_Radius(guard) || (guest.line == host.line && guest.stage < host.stage)) {
        return WILD_ACTIVITY_NONE;
    }
    return guest.temper == WILD_TEMPER_AGGRESSIVE && visitorLevel >= guardLevel ? WILD_ACTIVITY_STANDOFF : WILD_ACTIVITY_CHALLENGE;
}
