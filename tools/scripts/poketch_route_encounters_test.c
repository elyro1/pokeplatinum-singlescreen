#include <assert.h>
#include <string.h>

#include "constants/species.h"

#include "applications/poketch/route_encounters/data.h"

static BOOL SeenSet(void *context, u16 species)
{
    const u16 *seen = context;

    for (; *seen != SPECIES_NONE; seen++) {
        if (*seen == species) {
            return TRUE;
        }
    }

    return FALSE;
}

static BOOL CaughtSet(void *context, u16 species)
{
    return species == SPECIES_STARLY;
}

static void FillGrass(WildEncounters *data)
{
    static const int grass[MAX_GRASS_ENCOUNTERS] = {
        SPECIES_STARLY, SPECIES_BIDOOF, SPECIES_STARLY, SPECIES_BIDOOF, SPECIES_STARLY, SPECIES_BIDOOF, SPECIES_STARLY, SPECIES_BIDOOF, SPECIES_STARLY, SPECIES_BIDOOF, SPECIES_KRICKETOT, SPECIES_KRICKETOT
    };

    data->grassEncounters.encounterRate = 30;

    for (int i = 0; i < MAX_GRASS_ENCOUNTERS; i++) {
        data->grassEncounters.encounters[i].species = grass[i];
        data->grassEncounters.encounters[i].level = 3;
    }

    data->dayEncounters[0] = SPECIES_STARLY;
    data->dayEncounters[1] = SPECIES_BIDOOF;
    data->nightEncounters[0] = SPECIES_HOOTHOOT;
    data->nightEncounters[1] = SPECIES_KRICKETOT;
}

static void TestNoEncounters(void)
{
    WildEncounters data;
    memset(&data, 0, sizeof(data));
    assert(RouteEncounters_AvailableMethods(&data, FALSE) == 0);

    // A rate without species, or species without a rate, is not a method.
    data.surfEncounters.encounterRate = 10;
    data.oldRodEncounters.encounters[0].species = SPECIES_MAGIKARP;
    assert(RouteEncounters_AvailableMethods(&data, FALSE) == 0);
}

static void TestDedupeAndTime(void)
{
    WildEncounters data;
    memset(&data, 0, sizeof(data));
    FillGrass(&data);

    u16 seen[] = { SPECIES_BIDOOF, SPECIES_HOOTHOOT, SPECIES_NONE };
    RouteEncounterList list;

    RouteEncounters_BuildList(&data, ROUTE_ENCOUNTER_METHOD_WALK, TIMEOFDAY_MORNING, FALSE, SeenSet, CaughtSet, seen, &list);
    assert(list.count == 3);
    assert(list.mons[0].species == SPECIES_STARLY && list.mons[0].caught && list.mons[0].seen);
    assert(list.mons[1].species == SPECIES_BIDOOF && !list.mons[1].caught && list.mons[1].seen);
    assert(list.mons[2].species == SPECIES_KRICKETOT && !list.mons[2].seen);

    // Night replaces slots 2 and 3, adding Hoothoot ahead of Kricketot.
    RouteEncounters_BuildList(&data, ROUTE_ENCOUNTER_METHOD_WALK, TIMEOFDAY_LATE_NIGHT, FALSE, SeenSet, CaughtSet, seen, &list);
    assert(list.count == 4);
    assert(list.mons[2].species == SPECIES_HOOTHOOT && list.mons[2].seen);
    assert(list.mons[3].species == SPECIES_KRICKETOT);
}

static void TestGBASlots(void)
{
    WildEncounters data;
    memset(&data, 0, sizeof(data));
    FillGrass(&data);

    // Base slot 9 holds the only Bidoof here.
    data.grassEncounters.encounters[0].species = SPECIES_SHINX;
    data.grassEncounters.encounters[1].species = SPECIES_SHINX;
    data.grassEncounters.encounters[3].species = SPECIES_SHINX;
    data.grassEncounters.encounters[4].species = SPECIES_SHINX;
    data.grassEncounters.encounters[5].species = SPECIES_SHINX;
    data.grassEncounters.encounters[6].species = SPECIES_SHINX;
    data.grassEncounters.encounters[7].species = SPECIES_SHINX;
    data.dualSlotRubyEncounters[0] = SPECIES_SEVIPER;
    data.dualSlotRubyEncounters[1] = SPECIES_SEVIPER;
    data.dualSlotSapphireEncounters[0] = SPECIES_ZANGOOSE;
    data.dualSlotSapphireEncounters[1] = SPECIES_ZANGOOSE;
    data.dualSlotEmeraldEncouters[0] = SPECIES_SEVIPER;
    data.dualSlotEmeraldEncouters[1] = SPECIES_ZANGOOSE;
    data.dualSlotFireredEncounters[0] = SPECIES_GROWLITHE;
    data.dualSlotFireredEncounters[1] = SPECIES_GROWLITHE;
    data.dualSlotLeafgreenEncounters[0] = SPECIES_VULPIX;
    data.dualSlotLeafgreenEncounters[1] = SPECIES_VULPIX;

    u32 walk = 1 << ROUTE_ENCOUNTER_METHOD_WALK;
    u32 gba = 1 << ROUTE_ENCOUNTER_METHOD_GBA_SLOT;
    assert(RouteEncounters_AvailableMethods(&data, FALSE) == walk);
    assert(RouteEncounters_AvailableMethods(&data, TRUE) == (walk | gba));
    assert(RouteEncounters_StepMethod(walk | gba, ROUTE_ENCOUNTER_METHOD_WALK, 1) == ROUTE_ENCOUNTER_METHOD_GBA_SLOT);

    u16 seen[] = { SPECIES_VULPIX, SPECIES_NONE };
    RouteEncounterList list;

    RouteEncounters_BuildList(&data, ROUTE_ENCOUNTER_METHOD_GBA_SLOT, TIMEOFDAY_DAY, TRUE, SeenSet, CaughtSet, seen, &list);
    assert(list.count == 4);
    assert(list.mons[0].species == SPECIES_SEVIPER && list.mons[1].species == SPECIES_ZANGOOSE);
    assert(list.mons[2].species == SPECIES_GROWLITHE && list.mons[3].species == SPECIES_VULPIX && list.mons[3].seen);

    // Slots 8 and 9 leave the walking page while the GBA page replaces them.
    RouteEncounters_BuildList(&data, ROUTE_ENCOUNTER_METHOD_WALK, TIMEOFDAY_MORNING, FALSE, SeenSet, CaughtSet, seen, &list);
    assert(list.count == 4);
    RouteEncounters_BuildList(&data, ROUTE_ENCOUNTER_METHOD_WALK, TIMEOFDAY_MORNING, TRUE, SeenSet, CaughtSet, seen, &list);
    assert(list.count == 3);
    assert(list.mons[0].species == SPECIES_SHINX && list.mons[1].species == SPECIES_STARLY && list.mons[2].species == SPECIES_KRICKETOT);

    // No grass, no GBA page.
    data.grassEncounters.encounterRate = 0;
    assert(RouteEncounters_AvailableMethods(&data, TRUE) == 0);
}

static void TestMethods(void)
{
    WildEncounters data;
    memset(&data, 0, sizeof(data));
    FillGrass(&data);

    data.surfEncounters.encounterRate = 10;
    data.surfEncounters.encounters[0].species = SPECIES_TENTACOOL;
    data.surfEncounters.encounters[1].species = SPECIES_TENTACOOL;
    data.superRodEncounters.encounterRate = 40;
    data.superRodEncounters.encounters[4].species = SPECIES_GYARADOS;

    u32 methods = RouteEncounters_AvailableMethods(&data, FALSE);
    assert(methods == ((1 << ROUTE_ENCOUNTER_METHOD_WALK) | (1 << ROUTE_ENCOUNTER_METHOD_SURF) | (1 << ROUTE_ENCOUNTER_METHOD_SUPER_ROD)));

    assert(RouteEncounters_StepMethod(methods, ROUTE_ENCOUNTER_METHOD_WALK, 1) == ROUTE_ENCOUNTER_METHOD_SURF);
    assert(RouteEncounters_StepMethod(methods, ROUTE_ENCOUNTER_METHOD_SURF, 1) == ROUTE_ENCOUNTER_METHOD_SUPER_ROD);
    assert(RouteEncounters_StepMethod(methods, ROUTE_ENCOUNTER_METHOD_SUPER_ROD, 1) == ROUTE_ENCOUNTER_METHOD_WALK);
    assert(RouteEncounters_StepMethod(methods, ROUTE_ENCOUNTER_METHOD_WALK, -1) == ROUTE_ENCOUNTER_METHOD_SUPER_ROD);
    assert(RouteEncounters_StepMethod(1 << ROUTE_ENCOUNTER_METHOD_SURF, ROUTE_ENCOUNTER_METHOD_SURF, 1) == ROUTE_ENCOUNTER_METHOD_SURF);

    u16 seen[] = { SPECIES_NONE };
    RouteEncounterList list;

    RouteEncounters_BuildList(&data, ROUTE_ENCOUNTER_METHOD_SURF, TIMEOFDAY_DAY, FALSE, SeenSet, CaughtSet, seen, &list);
    assert(list.count == 1 && list.mons[0].species == SPECIES_TENTACOOL && !list.mons[0].seen);

    RouteEncounters_BuildList(&data, ROUTE_ENCOUNTER_METHOD_OLD_ROD, TIMEOFDAY_DAY, FALSE, SeenSet, CaughtSet, seen, &list);
    assert(list.count == 0);
}

int main(void)
{
    TestNoEncounters();
    TestDedupeAndTime();
    TestMethods();
    TestGBASlots();
    return 0;
}
