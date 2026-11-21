#include "dexmode_checker.h"

#include <nitro.h>
#include <string.h>

#include "pokedex.h"
#include "pokemon.h"
#include "savedata.h"

#include "port/gameplay/wild_randomizer.h"

u32 SaveData_GetDexMode(SaveData *saveData)
{
    Pokedex *dex = SaveData_GetPokedex(saveData);
    return IsNationalDexObtained(dex);
}

u32 IsNationalDexObtained(const Pokedex *dex)
{
    BOOL isNationalDexObtained = WildRandomizer_ShowsNationalDex(dex);

    return isNationalDexObtained == 1;
}

u32 GetDexNumber(u32 isNationalDexObtained, u32 monSpecies)
{
    return isNationalDexObtained == 0 ? Pokemon_SinnohDexNumber(monSpecies) : monSpecies;
}
