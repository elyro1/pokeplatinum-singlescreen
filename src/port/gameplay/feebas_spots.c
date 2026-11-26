#include "port/gameplay/feebas_spots.h"

#include "port/gameplay/gameplay_config.h"

#define ORIGINAL_SPOTS 4

static const u8 sSpotCounts[FEEBAS_SPOTS_COUNT] = { 4, 16, 64, 0 };

// As PlayerAvatar_IsFacingFeebasTile: one tile from each quarter of the list, picked by a byte of dailyRand.
static void ChooseOriginalSpots(u32 dailyRand, int numTiles, int *spots)
{
    int groupSize = numTiles / ORIGINAL_SPOTS;
    int excessTiles = numTiles % ORIGINAL_SPOTS;
    int tileOverflow = 0;

    for (int i = 0; i < ORIGINAL_SPOTS; i++) {
        int randTile = (dailyRand >> (24 - 8 * i)) & 0xFF;
        spots[i] = groupSize * i + (randTile % groupSize) + tileOverflow;

        if (excessTiles != 0) {
            tileOverflow++;
            excessTiles--;
        }
    }
}

static BOOL Contains(const int *spots, int count, int tile)
{
    for (int i = 0; i < count; i++) {
        if (spots[i] == tile) {
            return TRUE;
        }
    }

    return FALSE;
}

BOOL FeebasSpots_IsSpot(u32 dailyRand, int numTiles, int tile, u8 spotsSetting)
{
    if (tile < 0 || tile >= numTiles) {
        return FALSE;
    }

    if (spotsSetting == FEEBAS_SPOTS_ALL) {
        return TRUE;
    }

    if (numTiles < ORIGINAL_SPOTS) {
        return FALSE;
    }

    int spots[64];
    ChooseOriginalSpots(dailyRand, numTiles, spots);

    int wanted = spotsSetting < FEEBAS_SPOTS_COUNT ? sSpotCounts[spotsSetting] : ORIGINAL_SPOTS;
    if (wanted > numTiles) {
        wanted = numTiles;
    }

    // Extra spots: distinct tiles from a local LCG, so the game's RNG is not advanced.
    int count = ORIGINAL_SPOTS;
    u32 seed = dailyRand;
    while (count < wanted) {
        seed = seed * 1103515245 + 24691;
        int candidate = (int)((seed >> 16) % (u32)numTiles);
        if (!Contains(spots, count, candidate)) {
            spots[count++] = candidate;
        }
    }

    return Contains(spots, count, tile);
}
