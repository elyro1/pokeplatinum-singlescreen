#include "port/gameplay/wild_foraging.h"

#include <math.h>
#include <stdlib.h>

#include "generated/species.h"

#include "field/field_system.h"
#include "port/gameplay/wild_behavior.h"

#include "berry_patch_graphics.h"
#include "map_object.h"
#include "savedata_misc.h"

enum WildForager WildForaging_Interest(int species)
{
    switch (WildBehavior_Get(species).line) {
    case SPECIES_AIPOM:
    case SPECIES_BIDOOF:
    case SPECIES_HERACROSS:
    case SPECIES_MUNCHLAX:
    case SPECIES_PACHIRISU:
    case SPECIES_PINSIR:
    case SPECIES_TEDDIURSA:
    case SPECIES_TROPIUS:
        return WILD_FORAGER_TREES;
    case SPECIES_AZURILL:
    case SPECIES_BUNEARY:
    case SPECIES_CHATOT:
    case SPECIES_CLEFFA:
    case SPECIES_GIRAFARIG:
    case SPECIES_HAPPINY:
    case SPECIES_MURKROW:
    case SPECIES_PICHU:
    case SPECIES_PIDGEY:
    case SPECIES_PONYTA:
    case SPECIES_RATTATA:
    case SPECIES_SKITTY:
    case SPECIES_STARLY:
    case SPECIES_STANTLER:
    case SPECIES_SWINUB:
    case SPECIES_TAILLOW:
    case SPECIES_TURTWIG:
    case SPECIES_ZIGZAGOON:
        return WILD_FORAGER_BERRIES;
    default:
        return WILD_FORAGER_NONE;
    }
}

BOOL WildForaging_IsRipe(const BerryPatch *patch)
{
    return patch->growthStage == BERRY_GROWTH_STAGE_FRUIT && patch->berryID != 0 && patch->yield != 0;
}

// A plant can be harvested, wither or unload while the visitor approaches.
const BerryPatch *WildForaging_FindRipePatch(FieldSystem *field, int x, int z, int y, int radius)
{
    int index = 0;
    MapObject *object;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        if (!BerryPatchGraphics_IsBerryPatch(MapObject_GetGraphicsID(object)) || MapObject_GetY(object) != y
            || abs(MapObject_GetX(object) - x) + abs(MapObject_GetZ(object) - z) > radius) {
            continue;
        }
        int id = MapObject_GetDataAt(object, 0);
        if (id >= 0 && id < MAX_BERRY_PATCHES) {
            const BerryPatch *patch = &MiscSaveBlock_GetBerryPatches(field->saveData)[id];
            if (WildForaging_IsRipe(patch)) {
                return patch;
            }
        }
    }
    return NULL;
}

float WildForaging_Shake(int age)
{
    int t = age - WILD_FORAGE_IMPACT;
    if (t <= 0 || t >= 36) {
        return 0;
    }
    float decay = 1 - t / 36.0f;
    return 3.5f * decay * decay * sinf(t * 0.56f);
}
