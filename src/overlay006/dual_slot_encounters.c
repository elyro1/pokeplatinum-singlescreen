#include "overlay006/dual_slot_encounters.h"

#include <nitro.h>

#include "constants/versions.h"

#include "overlay006/wild_encounters.h"
#include "port/gameplay/gameplay_config.h"

#include "rtc.h"
#include "system.h"

int DualSlotEncounters_GetGBAVersion(void)
{
    if (gSystem.gbaCartridgeVersion != VERSION_NONE || !GameplayConfig_Get()->gbaSlotAllGames) {
        return gSystem.gbaCartridgeVersion;
    }

    // One game per calendar day, like swapping the cartridge, so its pair keeps
    // the retail 4% + 4% instead of sharing that with the other four games.
    RTCDate date;
    GetCurrentDate(&date);

    return VERSION_SAPPHIRE + RTC_ConvertDateToDay(&date) % (VERSION_LEAFGREEN - VERSION_SAPPHIRE + 1);
}

const int *DualSlotEncounters_GetPair(const WildEncounters *encounterData, int version)
{
    switch (version) {
    case VERSION_SAPPHIRE:
        return encounterData->dualSlotSapphireEncounters;
    case VERSION_RUBY:
        return encounterData->dualSlotRubyEncounters;
    case VERSION_EMERALD:
        return encounterData->dualSlotEmeraldEncouters;
    case VERSION_FIRERED:
        return encounterData->dualSlotFireredEncounters;
    case VERSION_LEAFGREEN:
        return encounterData->dualSlotLeafgreenEncounters;
    default:
        return NULL;
    }
}

void WildEncounters_ReplaceDualSlotEncounters(const WildEncounters *encounterData, const BOOL nationalDexObtained, int *param2, int *param3)
{
    if (!nationalDexObtained) {
        return;
    }

    const int *pair = DualSlotEncounters_GetPair(encounterData, DualSlotEncounters_GetGBAVersion());

    if (pair != NULL) {
        (*param2) = pair[0];
        (*param3) = pair[1];
    }
}
