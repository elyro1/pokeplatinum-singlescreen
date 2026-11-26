// berryGrowthSpeed and berryYieldMultiplier on the real berry patch code; NARC and heap calls are stubbed.
#include <assert.h>
#include <stdio.h>
#include "../../src/berry_patches.c"

int main(void)
{
    GameplayConfig_Init();
    GameplayConfig *config = GameplayConfig_Get();
    BerryGrowthData data[1] = { { 3, 15, 2 } }; // Cheri-like: 3 h stages
    BerryPatch patches[MAX_BERRY_PATCHES];
    memset(patches, 0, sizeof(patches));

    config->berryGrowthSpeed = BERRY_GROWTH_SPEED_1;
    config->berryYieldMultiplier = BERRY_YIELD_MULTIPLIER_1;
    BerryPatches_PlantInPatch(patches, 0, data, 1);
    assert(patches[0].stageMinutesRemaining == 180);
    assert(CalcPatchLifetime(&patches[0], data) == 180 * (1 + (3 + 4) * 10)); // matches the original formula
    BerryPatches_ElapseMinutes(patches, data, 4 * 180);
    assert(patches[0].growthStage == BERRY_GROWTH_STAGE_FRUIT && patches[0].stageMinutesRemaining == 720);
    int raw = patches[0].yield;
    assert(BerryPatches_GetPatchYield(patches, 0) == raw);
    config->berryYieldMultiplier = BERRY_YIELD_MULTIPLIER_3;
    assert(BerryPatches_GetPatchYield(patches, 0) == raw * 3);
    assert(BerryPatches_HarvestPatch(patches, 0) == raw * 3);

    // 4x: growth stages take 45 min, the fruit window stays 12 h.
    config->berryGrowthSpeed = BERRY_GROWTH_SPEED_4;
    BerryPatches_PlantInPatch(patches, 0, data, 1);
    assert(patches[0].stageMinutesRemaining == 45);
    BerryPatches_ElapseMinutes(patches, data, 4 * 45);
    assert(patches[0].growthStage == BERRY_GROWTH_STAGE_FRUIT && patches[0].stageMinutesRemaining == 720);
    BerryPatches_ElapseMinutes(patches, data, 719);
    assert(patches[0].growthStage == BERRY_GROWTH_STAGE_FRUIT);
    BerryPatches_ElapseMinutes(patches, data, 1);
    assert(patches[0].growthStage == BERRY_GROWTH_STAGE_SPROUTED && patches[0].stageMinutesRemaining == 45);

    // Switching 1x -> 8x mid-stage clamps the remaining time.
    config->berryGrowthSpeed = BERRY_GROWTH_SPEED_1;
    BerryPatches_PlantInPatch(patches, 1, data, 1);
    config->berryGrowthSpeed = BERRY_GROWTH_SPEED_8;
    BerryPatches_ElapseMinutes(patches, data, 1);
    assert(patches[1].growthStage == BERRY_GROWTH_STAGE_PLANTED && patches[1].stageMinutesRemaining == 21);

    // A jump past the lifetime clears the patch.
    BerryPatches_ElapseMinutes(patches, data, 22 * 31 + 720 * 10);
    assert(patches[1].growthStage == BERRY_GROWTH_STAGE_NONE);
    puts("Berry patch growth and yield checks passed.");
    return 0;
}

// Stubs for what BerryGrowthData_Init would load.
NARC *BerryData_NARC_ctor(u32 heapID) { return NULL; }
BerryData *BerryData_LoadFromOpenNARC(NARC *narc, u32 memberIdx, u32 heapID) { return NULL; }
void BerryData_NARC_dtor(NARC *narc) { }
u32 BerryData_GetAttribute(BerryData *berryData, u32 attributeID) { return 0; }
void *Heap_Alloc(u32 heapID, u32 size) { return NULL; }
void Heap_Free(void *ptr) { }
void ErrorHandling_AssertFail(void) { assert(0); }
