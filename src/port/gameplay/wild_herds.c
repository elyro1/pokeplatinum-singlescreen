#include "port/gameplay/wild_herds.h"

#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"

#define HERD_CELL_PERCENT 50
#define LEADER_PERCENT    60
#define LEADER_MIN_ODDS   5 // rare evolved forms stay rare

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

// The herd's own dice: one number per question.
static int Roll(u32 key, u32 question, int sides)
{
    return Mix(key, question) % sides;
}

int WildHerd_TimeBlock(int day, int hour)
{
    return day * 12 + hour / 2;
}

u32 WildHerd_Key(u32 seed, int map, int cellX, int cellZ, int timeBlock)
{
    u32 key = Mix(Mix(Mix(Mix(Mix(seed, 'H'), map), cellX), cellZ), timeBlock);
    if (Roll(key, 'E', 100) >= HERD_CELL_PERCENT) {
        return 0;
    }
    return key != 0 ? key : 1;
}

int WildHerd_Size(u32 key, int limit)
{
    int size = WILD_HERD_MIN + Roll(key, 'N', WILD_HERD_MAX - WILD_HERD_MIN + 1);
    if (size > limit) {
        size = limit;
    }
    return size < WILD_HERD_MIN ? 0 : size;
}

BOOL WildHerd_Drinks(u32 key)
{
    return Roll(key, 'W', 100) < 50;
}

int WildHerd_SleepRoll(u32 key)
{
    return Roll(key, 'S', 100);
}

void WildHerd_HomeTile(u32 key, int cellX, int cellZ, int attempt, int *x, int *z)
{
    int tile = Roll(key, 0x100 + attempt, WILD_HERD_CELL_TILES * WILD_HERD_CELL_TILES);
    *x = cellX * WILD_HERD_CELL_TILES + tile % WILD_HERD_CELL_TILES;
    *z = cellZ * WILD_HERD_CELL_TILES + tile / WILD_HERD_CELL_TILES;
}

BOOL WildHerd_ChooseSpecies(u32 key, const u16 *species, const u8 *odds, int count, u16 *leader, u16 *member)
{
    int picked = SPECIES_NONE, sum = 0; // 100 for a table, more with visitors
    for (int i = 0; i < count; i++) {
        sum += odds[i];
    }
    // A slot of a loner twice in a row leaves the cell empty: herds are rarer where few species form them.
    for (int attempt = 0; sum != 0 && attempt < 2 && picked == SPECIES_NONE; attempt++) {
        int roll = Roll(key, 0x200 + attempt, sum);
        for (int i = 0; i < count; i++) {
            roll -= odds[i];
            if (roll < 0) {
                if (WildBehavior_Get(species[i]).herd) {
                    picked = species[i];
                }
                break;
            }
        }
    }
    if (picked == SPECIES_NONE) {
        return FALSE;
    }
    WildBehavior line = WildBehavior_Get(picked);
    int low = picked, high = picked, lowStage = line.stage, highStage = line.stage;
    for (int i = 0; i < count; i++) {
        WildBehavior other = WildBehavior_Get(species[i]);
        if (other.line != line.line) {
            continue;
        }
        int total = 0;
        for (int j = 0; j < count; j++) {
            total += species[j] == species[i] ? odds[j] : 0;
        }
        if (total < LEADER_MIN_ODDS) {
            continue;
        }
        if (other.stage < lowStage) {
            low = species[i];
            lowStage = other.stage;
        }
        if (other.stage > highStage) {
            high = species[i];
            highStage = other.stage;
        }
    }
    *member = low;
    // An evolved form that was rolled itself always leads.
    *leader = high != picked && Roll(key, 'L', 100) >= LEADER_PERCENT ? picked : high;
    return TRUE;
}

BOOL WildHerd_IsYoung(int leader, int member)
{
    WildBehavior adult = WildBehavior_Get(leader);
    WildBehavior young = WildBehavior_Get(member);
    return adult.line == young.line && adult.stage > young.stage;
}

int WildHerd_ProtectionScore(BOOL parent, int separation, int dangerDistance)
{
    // Prefer a tile between the two. The youngster tries to get behind the parent.
    if (parent) {
        return -3 * separation - 2 * dangerDistance;
    }
    return 2 * dangerDistance - separation;
}
