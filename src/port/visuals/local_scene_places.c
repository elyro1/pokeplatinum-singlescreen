#include "local_scene_motion.h"

static LocalSceneActor *Prop(LocalScene *scene, int effect, float x, float z, float lift)
{
    LocalSceneActor *a = AddActor(scene, 0, x, z, DIR_SOUTH);
    a->effect = effect;
    a->lift = lift;
    return a;
}

static LocalSceneActor *Pace(LocalScene *scene, int graphics, int x, int z, int distance, float t, float trip, float rest)
{
    LocalSceneActor *a = AddActor(scene, graphics, x, z, DIR_SOUTH);
    WalkBothWays(a, distance, 0, t, trip, rest);
    return a;
}

static void Photograph(LocalScene *scene, int x, int z, float t)
{
    LocalSceneActor *camera = AddActor(scene, OBJ_EVENT_GFX_CAMERAMAN, x, z, DIR_EAST);
    camera->dip = 3 * Hop(t, 6, 2);
    if (Cycle(t, 6) > 1 && Cycle(t, 6) < 1.24f) {
        camera->effect = LOCAL_FLASH;
    }
}

static void Sandgem(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "lab fieldwork";
    int researcher = Pick(now, OBJ_EVENT_GFX_SCIENTIST_F, OBJ_EVENT_GFX_SCIENTIST_M, OBJ_EVENT_GFX_POKEMON_BREEDER_F);
    AddActor(scene, researcher, 167, 846, DIR_EAST)->dip = 3 * Hop(t, 8, 2);
    AddActor(scene, OBJ_EVENT_GFX_SCHOOL_KID_M, 174, 846, DIR_WEST)->lift = 3 * Hop(t - 4, 8, 0.6f);
    if (now.sprites) {
        int starter = Pick(now, SPECIES_TURTWIG, SPECIES_CHIMCHAR, SPECIES_PIPLUP);
        LocalSceneActor *a = Pokemon(scene, starter, 169, 846, DIR_WEST, t);
        WalkBothWays(a, 3, 0, t - 1, 2, 2);
        a->lift = (4 + 2 * now.variant) * Hop(t - 3, 8, 0.65f);
    } else {
        Pace(scene, OBJ_EVENT_GFX_SCHOOL_KID_F, 169, 846, 3, t, 2, 2);
    }
}

static void CycleShop(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "test rides";
    AddActor(scene, OBJ_EVENT_GFX_WORKER, 306, 541, DIR_SOUTH)->dip = 4 * Hop(t, 7, 1.6f);
    for (int i = 0; i < (now.variant == 2 ? 2 : 1); i++) {
        float age = Cycle(t + i * 3.5f, 7);
        int rider = (now.variant + i) % 2 ? OBJ_EVENT_GFX_CYCLIST_F : OBJ_EVENT_GFX_CYCLIST_M;
        LocalSceneActor *a = AddActor(scene, rider, 301, 542, DIR_NORTH);
        // Return to the mechanic for a tune-up at the end of each lap.
        Circuit(a, 5, 2, 5 + fminf(14, age * 2.8f));
        if (age >= 5) {
            a->dir = DIR_NORTH;
            a->frame = 0;
        }
    }
}

static void DepartmentStore(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "department store deliveries";
    AddActor(scene, OBJ_EVENT_GFX_CASHIER_F, 702, 604, DIR_SOUTH)->dip = 2 * Hop(t - 2, 9, 1);
    LocalSceneActor *porter = Pace(scene, OBJ_EVENT_GFX_WORKER, 697, 605, 4, t, 2.5f, 2);
    porter->dip = 4 * Hop(t - 2, 9, 1);
    if (Cycle(t, 9) < 2.5f) {
        porter->effect = LOCAL_CRATE;
    }
    int shopper = Pick(now, OBJ_EVENT_GFX_RICH_BOY, OBJ_EVENT_GFX_BEAUTY, OBJ_EVENT_GFX_COLLECTOR);
    LocalSceneActor *a = Pace(scene, shopper, 703, 605, 4, t + 6.5f, 2.5f, 2);
    if (Cycle(t, 9) > 2.5f && Cycle(t, 9) < 5) {
        a->effect = LOCAL_CRATE;
    }
}

static void Celestic(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "ruin stories";
    int elder = now.variant == 1 ? OBJ_EVENT_GFX_EXPERT_M : OBJ_EVENT_GFX_EXPERT_F;
    AddActor(scene, elder, 460, 523, Cycle(t, 9) < 3 ? DIR_NORTH : DIR_SOUTH)->dip = 3 * Hop(t - 3, 9, 1);
    for (int i = 0; i < 2 + now.variant; i++) {
        LocalSceneActor *child = AddActor(scene, i % 2 ? OBJ_EVENT_GFX_SCHOOL_KID_F : OBJ_EVENT_GFX_SCHOOL_KID_M, 459 + i * 2 + (i >= 2 ? 2 : 0), 524, DIR_NORTH);
        child->lift = 4 * Hop(t - 4 - 0.3f * i, 9, 0.5f);
    }
    if (Cycle(t, 9) < 3) {
        Prop(scene, LOCAL_STARS, 460, 523, 19);
    }
}

static void FightArea(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "ferry arrivals";
    AddActor(scene, OBJ_EVENT_GFX_SAILOR, 632, 433, DIR_SOUTH)->dip = 3 * Hop(t, 4, 1);
    static const int visitors[] = { OBJ_EVENT_GFX_BLACK_BELT, OBJ_EVENT_GFX_ACE_TRAINER_F, OBJ_EVENT_GFX_COWGIRL, OBJ_EVENT_GFX_ACE_TRAINER_M };
    for (int i = 0; i < 3; i++) {
        LocalSceneActor *a = AddActor(scene, visitors[(now.variant + i) % 4], 625, 434, DIR_EAST);
        Circuit(a, 13, 1, 4 + t * 2.4f - i * 2);
    }
}

static void Battleground(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "sparring";
    int coach = Pick(now, OBJ_EVENT_GFX_BLACK_BELT, OBJ_EVENT_GFX_BATTLE_GIRL, OBJ_EVENT_GFX_EXPERT_M);
    int partner = Pick(now, SPECIES_MACHOP, SPECIES_RIOLU, SPECIES_CROAGUNK);
    for (int i = 0; i < 2; i++) {
        float age = Cycle(t - 3 * i, 6);
        LocalSceneActor *a = i && now.sprites ? Pokemon(scene, partner, 658, 340, DIR_WEST, age)
                                              : AddActor(scene, i ? OBJ_EVENT_GFX_ACE_TRAINER_F : coach, 653 + i * 5, 340, i ? DIR_WEST : DIR_EAST);
        float attack = Hop(age, 6, 1.1f);
        a->x += (i ? -1 : 1) * 2.8f * attack;
        a->lift = 5 * attack + 4 * Hop(age - 3.3f, 6, 0.6f);
        a->dip = 4 * Hop(age - 2.5f, 6, 0.6f);
        if (attack > 0.9f) {
            a->effect = LOCAL_SPARKS;
        }
    }
}

static void Portrait(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "ribbon portraits";
    Photograph(scene, 818, 457, t);
    int guest = Pick(now, OBJ_EVENT_GFX_SOCIALITE, OBJ_EVENT_GFX_LADY, OBJ_EVENT_GFX_BEAUTY);
    AddActor(scene, guest, 824, 457, DIR_WEST)->dip = 3 * Hop(t - 2, 6, 1);
    if (now.sprites) {
        int model = Pick(now, SPECIES_GLAMEOW, SPECIES_BUNEARY, SPECIES_ROSELIA);
        LocalSceneActor *a = Pokemon(scene, model, 821, 457, DIR_WEST, t);
        a->lift = 6 * Hop(t - 0.8f, 6, 0.6f);
        if (Cycle(t, 6) < 2) {
            a->effect = LOCAL_STARS;
        }
    }
}

static void Frontier(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "victory parade";
    int winner = Pick(now, OBJ_EVENT_GFX_ACE_TRAINER_F, OBJ_EVENT_GFX_ACE_TRAINER_M, OBJ_EVENT_GFX_YOUNGSTER);
    LocalSceneActor *a = Pace(scene, winner, 43, 51, 10, t, 5, 1);
    a->effect = LOCAL_STARS;
    for (int i = 0; i < 4; i++) {
        int x = 43 + 3 * i;
        LocalSceneActor *fan = AddActor(scene, i % 2 ? OBJ_EVENT_GFX_LASS : OBJ_EVENT_GFX_POKEFAN_M, x, 50, DIR_SOUTH);
        if (fabsf(a->x - x) < 2.5f) {
            fan->lift = 4 * Hop(t, 0.8f, 0.45f);
        }
    }
}

static void Lesson(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "throwing lesson";
    float age = Cycle(t, 6);
    AddActor(scene, OBJ_EVENT_GFX_YOUNGSTER, 174, 820, DIR_EAST)->dip = 4 * Hop(age, 6, 0.8f);
    AddActor(scene, OBJ_EVENT_GFX_LASS, 174, 819, DIR_EAST)->lift = 3 * Hop(age - 2, 6, 0.6f);
    if (age > 0.5f && age < 3) {
        float u = fminf(1, (age - 0.5f) / 1.4f);
        Prop(scene, LOCAL_BALL, 174 + 5 * u, 820, 3 + 9 * (1 - u) + 15 * sinf(u * CIRCLE / 2));
    }
    int species = Pick(now, SPECIES_STARLY, SPECIES_BIDOOF, SPECIES_SHINX);
    LocalSceneActor *a = now.sprites ? Pokemon(scene, species, 179, 820, DIR_WEST, t)
                                     : AddActor(scene, OBJ_EVENT_GFX_SCHOOL_KID_M, 179, 820, DIR_WEST);
    a->lift = (6 + now.variant * 3) * Hop(age - 1.45f, 6, 0.85f);
    a->z -= Shuttle(age - 1.45f, 0.42f, 2.58f);
}

static void Race(LocalScene *scene, LocalConditions now, float t, BOOL wet)
{
    scene->name = wet ? "rain runners" : "Oreburgh sprint";
    int x = wet ? 624 : 218, z = wet ? 581 : 757;
    for (int i = 0; i < 2; i++) {
        int runner = wet ? OBJ_EVENT_GFX_JOGGER : (i ? OBJ_EVENT_GFX_LASS : OBJ_EVENT_GFX_YOUNGSTER);
        float trip = i == now.variant ? 1.6f : 2.2f;
        LocalSceneActor *a = Pace(scene, runner, x, z + 2 * i, 6, t, trip, 4 - trip);
        if (wet && Cycle(t, 4) < trip) {
            a->effect = LOCAL_DROPS;
        } else if (Cycle(t, 4) > 2.3f) {
            a->dir = i ? DIR_NORTH : DIR_SOUTH;
            a->dip = 3 * Hop(t, 1, 0.8f);
        }
    }
    if (!wet && now.sprites) {
        int partner = Pick(now, SPECIES_SHINX, SPECIES_STARLY, SPECIES_KRICKETOT);
        LocalSceneActor *a = Pokemon(scene, partner, x, z + 1, DIR_SOUTH, t);
        WalkBothWays(a, 6, 0, t - 0.5f, 1.8f, 2.2f);
    }
}

static void Meadow(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "butterfly count";
    LocalSceneActor *watcher = Pace(scene, OBJ_EVENT_GFX_BUG_CATCHER, 169, 724, 4, t, 3, 1);
    watcher->dir = DIR_NORTH;
    watcher->lift = 3 * Hop(t - 3, 4, 0.5f);
    int species = Pick(now, SPECIES_BEAUTIFLY, SPECIES_BUTTERFREE, SPECIES_MOTHIM);
    for (int i = 0; i <= now.variant; i++) {
        float angle = t * 1.5f + i * CIRCLE / 3;
        float x = 171 + 2.7f * cosf(angle), z = 722.5f + 0.5f * sinf(2 * angle);
        float height = 8 + 5 * sinf(angle * 2);
        if (now.sprites) {
            Pokemon(scene, species, x, z, sinf(angle) > 0 ? DIR_WEST : DIR_EAST, t * 3)->lift = height;
        } else {
            Prop(scene, LOCAL_PETALS, x, z, height);
        }
    }
}

static void Leapfrog(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "leapfrog";
    int partner = Pick(now, SPECIES_BUDEW, SPECIES_BUNEARY, SPECIES_HOPPIP);
    LocalSceneActor *jumper = Pace(scene, OBJ_EVENT_GFX_TWIN, 175, 684, 6, t, 2, 2);
    jumper->lift = (22 + now.variant * 3) * Hop(t - 0.4f, 4, 1.2f);
    LocalSceneActor *base = AddActor(scene, OBJ_EVENT_GFX_TWIN, 178, 684, DIR_SOUTH);
    base->dip = 6 * Hop(t, 4, 2);
    if (now.sprites) {
        Pokemon(scene, partner, 180, 683, DIR_SOUTH, t)->lift = 6 * Hop(t - 1.65f, 4, 0.6f);
    }
}

static void Picnic(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "riverside picnic";
    AddActor(scene, OBJ_EVENT_GFX_PICNICKER, 214, 617, DIR_WEST)->dip = 3 * Hop(t - 2, 8, 1);
    LocalSceneActor *camper = Pace(scene, OBJ_EVENT_GFX_CAMPER, 209, 617, 3, t, 2, 2);
    if (Cycle(t, 8) < 2.5f) {
        camper->effect = LOCAL_CRATE;
    }
    if (now.sprites) {
        int guest = Pick(now, SPECIES_BUIZEL, SPECIES_SHELLOS, SPECIES_PACHIRISU);
        LocalSceneActor *a = Pokemon(scene, guest, 210, 618, DIR_NORTH, t);
        WalkBothWays(a, 3, 0, t - 1, 1.6f, 2.4f);
        a->lift = 4 * Hop(t - 3, 8, 0.55f);
    } else {
        AddActor(scene, Pick(now, OBJ_EVENT_GFX_HIKER, OBJ_EVENT_GFX_COWGIRL, OBJ_EVENT_GFX_YOUNGSTER), 212, 616, DIR_SOUTH);
    }
}

static void Fishing(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "first bite";
    int fish = Pick(now, SPECIES_MAGIKARP, SPECIES_GOLDEEN, SPECIES_FINNEON);
    AddActor(scene, OBJ_EVENT_GFX_FISHERMAN, 264, 534, DIR_EAST)->dip = 5 * Hop(t, 7, 1.6f);
    AddActor(scene, OBJ_EVENT_GFX_YOUNGSTER, 264, 536, DIR_EAST)->lift = 4 * Hop(t - 1.4f, 7, 0.6f);
    float jump = Hop(t - 0.8f, 7, 1.1f);
    if (now.sprites && jump > 0) {
        LocalSceneActor *a = Pokemon(scene, fish, 266 + now.variant, 535, DIR_WEST, t);
        a->lift = 14 * jump;
        a->effect = LOCAL_WAKE;
    } else {
        Prop(scene, LOCAL_WAKE, 266 + now.variant, 535, 0);
    }
}

static void HillPractice(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "hill starts";
    AddActor(scene, OBJ_EVENT_GFX_HIKER, 303, 709, DIR_EAST)->lift = 4 * Hop(t, 6, 0.5f);
    for (int i = 0; i < 2; i++) {
        LocalSceneActor *a = AddActor(scene, i ? OBJ_EVENT_GFX_CYCLIST_F : OBJ_EVENT_GFX_CYCLIST_M, 305 + 2 * i, 715, DIR_NORTH);
        WalkBothWays(a, 0, -7, t - i * (0.25f + now.variant * 0.45f), 1.45f, 1.55f);
        if (a->z == 715) {
            a->effect = LOCAL_DUST;
        }
    }
}

static void BerryClass(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "berry class";
    AddActor(scene, OBJ_EVENT_GFX_EXPERT_M, 435, 715, DIR_EAST)->dip = 3 * Hop(t, 5, 1.2f);
    int helper = Pick(now, OBJ_EVENT_GFX_LASS, OBJ_EVENT_GFX_POKEMON_BREEDER_M, OBJ_EVENT_GFX_SCHOOL_KID_F);
    LocalSceneActor *a = Pace(scene, helper, 436, 715, 2, t, 1, 2.5f);
    if (Cycle(t, 3.5f) > 1) {
        a->dir = DIR_NORTH;
        a->effect = LOCAL_DROPS;
        a->dip = 3 * Hop(t - 1, 3.5f, 1.8f);
    }
}

static void LostTower(LocalScene *scene, LocalConditions now, float t)
{
    if (now.hour >= 19 || now.hour < 6) {
        scene->name = "wandering lights";
        for (int i = 0; i <= now.variant; i++) {
            float angle = t * 0.8f + i * 2;
            Prop(scene, LOCAL_BEACON, 562 + 2 * cosf(angle), 687 + sinf(angle), 16 + 7 * sinf(2 * angle));
        }
    } else {
        scene->name = "tower offerings";
        int visitor = Pick(now, OBJ_EVENT_GFX_EXPERT_F, OBJ_EVENT_GFX_GENTLEMAN, OBJ_EVENT_GFX_POKEFAN_F);
        LocalSceneActor *a = AddActor(scene, visitor, 563, 689, DIR_NORTH);
        WalkBothWays(a, 0, -3, t, 2, 4);
        if (Cycle(t, 12) > 2 && Cycle(t, 12) < 6) {
            a->dip = 4 * Hop(t - 2, 12, 3);
            a->effect = LOCAL_PETALS;
        }
    }
}

static void MilkRun(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "cafe milk run";
    int farmer = Pick(now, OBJ_EVENT_GFX_RANCHER, OBJ_EVENT_GFX_COWGIRL, OBJ_EVENT_GFX_POKEMON_BREEDER_M);
    for (int i = 0; i < 2; i++) {
        LocalSceneActor *a = i == 1 && now.sprites ? Pokemon(scene, SPECIES_MILTANK, 560, 597, DIR_NORTH, t)
                                                   : AddActor(scene, i ? OBJ_EVENT_GFX_WAITER : farmer, 560, 597, DIR_NORTH);
        Circuit(a, 6, 2, t * 2 + 5 - 2.4f * i);
        if (!i && a->z == 597) {
            a->effect = LOCAL_CRATE;
        }
    }
}

static void Expedition(LocalScene *scene, LocalConditions now, float t, BOOL snow)
{
    scene->name = snow ? "whiteout patrol" : "fog guides";
    int x = snow ? 301 : 494, z = snow ? 312 : 530;
    int guide = snow ? OBJ_EVENT_GFX_ACE_TRAINER_SNOW_F : OBJ_EVENT_GFX_EXPERT_M;
    int companion = snow ? Pick(now, SPECIES_SWINUB, SPECIES_SNOVER, SPECIES_SNORUNT) : Pick(now, SPECIES_PSYDUCK, SPECIES_NOCTOWL, SPECIES_MEDITITE);
    for (int i = 0; i < 3 + now.variant; i++) {
        LocalSceneActor *a = i == 1 && now.sprites ? Pokemon(scene, companion, x, z, DIR_EAST, t)
                                                   : AddActor(scene, i ? OBJ_EVENT_GFX_HIKER : guide, x, z, DIR_EAST);
        Circuit(a, 6, snow ? 2 : 1, t * (snow ? 1.3f : 1.9f) + 4 - i * 2);
        if (!i) {
            Prop(scene, LOCAL_BEACON, a->x, a->z, 28 + 2 * sinf(t * 3));
        }
    }
}

static void Meditation(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "balance practice";
    int instructor = Pick(now, OBJ_EVENT_GFX_BLACK_BELT, OBJ_EVENT_GFX_EXPERT_M, OBJ_EVENT_GFX_BATTLE_GIRL);
    AddActor(scene, instructor, 373, 524, DIR_EAST)->dip = 4 * Hop(t, 7, 2);
    for (int i = 0; i < 2; i++) {
        float rise = Shuttle(t - i * 0.6f, 2, 1.5f);
        if (now.sprites) {
            int species = Pick(now, SPECIES_MEDITITE, SPECIES_CHINGLING, SPECIES_BRONZOR);
            Pokemon(scene, species, 375 + i * 2, 524, DIR_WEST, t)->lift = (10 + i * 4) * rise;
        } else {
            AddActor(scene, i ? OBJ_EVENT_GFX_BATTLE_GIRL : OBJ_EVENT_GFX_EXPERT_F, 375 + i * 2, 524, DIR_WEST)->dip = 4 * rise;
        }
    }
}

static void Survey(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "stone survey";
    AddActor(scene, OBJ_EVENT_GFX_RUIN_MANIAC, 432, 527, DIR_NORTH)->dip = 4 * Hop(t, 6, 2);
    int aide = Pick(now, OBJ_EVENT_GFX_SCIENTIST_M, OBJ_EVENT_GFX_COLLECTOR, OBJ_EVENT_GFX_HIKER);
    LocalSceneActor *a = Pace(scene, aide, 429, 528, 2, t, 1.5f, 1.5f);
    if (Cycle(t, 6) > 1.5f && Cycle(t, 6) < 3) {
        a->dir = DIR_EAST;
        a->effect = LOCAL_SPARKS;
    }
}

static void Mansion(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "garden promenade";
    int pet = Pick(now, SPECIES_MEOWTH, SPECIES_PICHU, SPECIES_EEVEE);
    int guest = Pick(now, OBJ_EVENT_GFX_LADY, OBJ_EVENT_GFX_RICH_BOY, OBJ_EVENT_GFX_BEAUTY);
    int walkers[] = { OBJ_EVENT_GFX_SOCIALITE, guest, OBJ_EVENT_GFX_GENTLEMAN };
    for (int i = 0; i < 3; i++) {
        LocalSceneActor *a = i == 1 && now.sprites ? Pokemon(scene, pet, 468, 781, DIR_EAST, t)
                                                   : AddActor(scene, walkers[i], 468, 781, DIR_EAST);
        Circuit(a, 6, 2, t * 1.6f - 2 * i);
    }
}

static void Mud(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "marsh puddles";
    AddActor(scene, OBJ_EVENT_GFX_PARASOL_LADY, 522, 850, DIR_WEST)->dip = 2 * Hop(t, 4, 1);
    for (int i = 0; i < 2; i++) {
        int species = Pick(now, SPECIES_WOOPER, SPECIES_CROAGUNK, SPECIES_PSYDUCK);
        LocalSceneActor *a = i && now.sprites ? Pokemon(scene, species, 516, 851, DIR_EAST, t)
                                              : AddActor(scene, i ? OBJ_EVENT_GFX_LASS : OBJ_EVENT_GFX_YOUNGSTER, 516, 849 + 2 * i, DIR_EAST);
        float age = t - i * 0.35f;
        WalkBothWays(a, 4, 0, age, 2, 1.5f);
        a->lift = (5 + 3 * now.variant) * Hop(age, 1, 0.65f);
        if (a->lift == 0) {
            a->effect = LOCAL_DROPS;
        }
    }
}

static void Beach(LocalScene *scene, LocalConditions now, float t, BOOL shells)
{
    scene->name = shells ? "shell hunt" : "sandcastles";
    int x = shells ? 170 : 669, z = shells ? 871 : 837;
    for (int i = 0; i < 2; i++) {
        float age = t - i * 1.4f;
        LocalSceneActor *a = Pace(scene, i ? OBJ_EVENT_GFX_TUBER_F : OBJ_EVENT_GFX_TUBER_M, x + 3 * i, z, 2, age, 1, 3);
        if (Cycle(age, 4) > 1) {
            a->dir = shells ? DIR_NORTH : DIR_SOUTH;
            a->dip = 4 * Hop(age - 1, 4, 2);
            if (!shells) {
                a->effect = LOCAL_DUST;
            }
        }
    }
    if (shells) {
        for (int i = 0; i <= now.variant; i++) {
            Prop(scene, LOCAL_SHELL, x + i * 2, z - 1, 1);
        }
    } else {
        for (int i = 0; i <= now.variant; i++) {
            Prop(scene, LOCAL_SANDCASTLE, x + 2 + 1.75f * i, z + 1, 0);
        }
    }
}

static void Tunnel(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "tunnel spoil";
    LocalSceneActor *digger = AddActor(scene, OBJ_EVENT_GFX_RUIN_MANIAC, 714, 670, DIR_WEST);
    digger->dip = 4 * Hop(t, 2, 1.4f);
    if (digger->dip > 2) {
        digger->effect = LOCAL_DUST;
    }
    int helper = Pick(now, SPECIES_GEODUDE, SPECIES_DIGLETT, SPECIES_SHIELDON);
    LocalSceneActor *a = now.sprites ? Pokemon(scene, helper, 715, 670, DIR_WEST, t)
                                     : AddActor(scene, Pick(now, OBJ_EVENT_GFX_WORKER, OBJ_EVENT_GFX_HIKER, OBJ_EVENT_GFX_BLACK_BELT), 715, 670, DIR_WEST);
    WalkBothWays(a, 3, 0, t - 0.6f, 1.5f, 2.5f);
    if (Cycle(t, 8) < 2.1f) {
        a->effect = LOCAL_DUST;
    }
}

static void SkiSchool(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "slalom";
    int count = 2 + now.variant;
    for (int i = 0; i < count; i++) {
        LocalSceneActor *a = AddActor(scene, i % 2 ? OBJ_EVENT_GFX_SKIER_M : OBJ_EVENT_GFX_SKIER_F, 326, 401, DIR_EAST);
        Circuit(a, 7, 2, t * 2.5f - i * 2.2f);
        if (a->dir == DIR_EAST) {
            a->z += 0.6f * (1 - cosf((a->x - 326) * CIRCLE * 2 / 7));
        }
    }
}

static void Music(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "canal concert";
    int artist = Pick(now, OBJ_EVENT_GFX_GUITARIST, OBJ_EVENT_GFX_IDOL, OBJ_EVENT_GFX_CLOWN);
    LocalSceneActor *a = AddActor(scene, artist, 82, 755, DIR_EAST);
    a->effect = LOCAL_NOTE;
    a->dip = 2 * Hop(t, 1, 0.6f);
    for (int i = 0; i < 3; i++) {
        LocalSceneActor *fan = i == 0 && now.sprites ? Pokemon(scene, SPECIES_CHATOT, 84, 754, DIR_WEST, t)
                                                     : AddActor(scene, i == 2 ? OBJ_EVENT_GFX_LASS : OBJ_EVENT_GFX_YOUNGSTER, 84 + 2 * i, 754, DIR_WEST);
        fan->lift = 5 * Hop(t - i * 0.25f, 1.5f, 0.48f);
    }
}

static LocalSceneActor *Swim(LocalScene *scene, int graphics, int species, int x, int z, float t)
{
    LocalSceneActor *a = species ? Pokemon(scene, species, x, z, DIR_SOUTH, t) : AddActor(scene, graphics, x, z, DIR_SOUTH);
    a->effect = LOCAL_WAKE;
    a->lift = 1 + sinf(5 * t);
    return a;
}

static void SwimLanes(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "swim lanes";
    int partner = Pick(now, SPECIES_BUIZEL, SPECIES_MANTYKE, SPECIES_PSYDUCK);
    for (int i = 0; i < 3; i++) {
        int swimmer = i == 0 ? OBJ_EVENT_GFX_SWIMMER_F : OBJ_EVENT_GFX_SWIMMER_M;
        float age = t + ((i + now.variant) % 3) * 0.6f;
        LocalSceneActor *a = Swim(scene, swimmer, i == 1 && now.sprites ? partner : 0, 170 + 2 * i, 899, age);
        WalkBothWays(a, 0, 7, age, 3, 2);
        if (a->z == 906) {
            a->dir = DIR_NORTH;
        }
    }
}

static void Park(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "Pal Park sightings";
    Photograph(scene, 297, 912, t);
    AddActor(scene, OBJ_EVENT_GFX_COLLECTOR, 303, 912, DIR_WEST)->lift = 3 * Hop(t - 1, 6, 0.6f);
    int visitor = Pick(now, SPECIES_SKITTY, SPECIES_SPINDA, SPECIES_ZIGZAGOON);
    LocalSceneActor *a = now.sprites ? Pokemon(scene, visitor, 299, 912, DIR_WEST, t)
                                     : AddActor(scene, Pick(now, OBJ_EVENT_GFX_SCHOOL_KID_M, OBJ_EVENT_GFX_LASS, OBJ_EVENT_GFX_YOUNGSTER), 299, 912, DIR_WEST);
    WalkBothWays(a, 2, 0, t - 1.5f, 1, 2);
    a->lift = 5 * Hop(t - 0.8f, 6, 0.65f);
}

static void FanClub(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "Pikachu fan club";
    for (int i = 0; i < 3 + now.variant; i++) {
        BOOL pika = now.sprites && i % 2;
        LocalSceneActor *a = pika ? Pokemon(scene, SPECIES_PIKACHU, 797, 785, DIR_SOUTH, t)
                                  : AddActor(scene, i % 3 ? OBJ_EVENT_GFX_POKEFAN_F : OBJ_EVENT_GFX_POKEFAN_M, 797, 785, DIR_SOUTH);
        Circuit(a, 6, 2, t * 2.6f - 2 * i);
        if (pika && Cycle(t - i, 4) < 0.6f) {
            a->effect = LOCAL_SPARKS;
        }
    }
}

static void Shoal(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "leaping shoal";
    int fish = Pick(now, SPECIES_FINNEON, SPECIES_REMORAID, SPECIES_MAGIKARP);
    for (int i = 0; i < 2 + now.variant; i++) {
        float age = t - i * 0.45f;
        int x = 848 + i;
        float z = 675 + Shuttle(age, 4.5f, 1) * 9;
        if (now.sprites) {
            LocalSceneActor *a = Swim(scene, 0, fish, x, 675, age);
            WalkBothWays(a, 0, 9, age, 4.5f, 1);
            a->lift += (9 + i * 2) * Hop(age, 2.75f, 0.86f);
        } else {
            Prop(scene, LOCAL_WAKE, x, z, 0);
        }
    }
}

static void Gratitude(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "gratitude flowers";
    int guest = Pick(now, OBJ_EVENT_GFX_LASS, OBJ_EVENT_GFX_EXPERT_F, OBJ_EVENT_GFX_ACE_TRAINER_F);
    for (int i = 0; i < 2; i++) {
        float age = t - i * 2;
        LocalSceneActor *a = AddActor(scene, i ? OBJ_EVENT_GFX_ARTIST : guest, 908 + 3 * i, 497, DIR_NORTH);
        WalkBothWays(a, 0, -2, age, 1.8f, 4);
        if (a->z == 495) {
            a->dip = 4 * Hop(age - 2, 11.6f, 2.6f);
            a->effect = LOCAL_PETALS;
        }
    }
}

static void Relay(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "relay practice";
    static const int runners[] = { OBJ_EVENT_GFX_ACE_TRAINER_M, OBJ_EVENT_GFX_BATTLE_GIRL, OBJ_EVENT_GFX_JOGGER };
    LocalSceneActor *pair[2];
    for (int i = 0; i < 2; i++) {
        pair[i] = AddActor(scene, runners[(i + now.variant) % 3], 616 + 6 * i, 384, i ? DIR_WEST : DIR_EAST);
        WalkBothWays(pair[i], i ? -2 : 2, 0, t, 1.5f, 1.5f);
        pair[i]->dip = 3 * Hop(t - 1.5f - i * 6, 12, 0.6f);
    }
    float pass = Shuttle(t - 1.75f, 1, 5);
    float x = pair[0]->x + 0.45f + (pair[1]->x - pair[0]->x - 0.9f) * pass;
    Prop(scene, LOCAL_BALL, x, 384.2f, 11 + 9 * Hop(t - 1.75f, 6, 1));
}

static void Trader(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "island trade";
    int visitor = Pick(now, OBJ_EVENT_GFX_SAILOR, OBJ_EVENT_GFX_GENTLEMAN, OBJ_EVENT_GFX_COLLECTOR);
    AddActor(scene, visitor, 737, 341, DIR_EAST)->dip = 3 * Hop(t, 7, 0.9f);
    AddActor(scene, OBJ_EVENT_GFX_FISHERMAN, 742, 341, DIR_WEST)->dip = 3 * Hop(t - 3.5f, 7, 0.9f);
    // Toss the balls across the path, then show the partners at their new ends.
    for (int i = 0; i < 2; i++) {
        float age = t + i * 3.5f;
        float x = 738 + 3 * Shuttle(age, 1.5f, 2);
        float arc = Hop(age, 3.5f, 1.5f);
        if (now.sprites && arc == 0) {
            Pokemon(scene, i ? SPECIES_FINNEON : SPECIES_MAGIKARP, x, 341 + i, x == 738 ? DIR_WEST : DIR_EAST, age)->lift = 6 * Hop(age - 1.5f, 3.5f, 0.8f);
        } else {
            Prop(scene, LOCAL_BALL, x, 341 + i, 6 + 13 * arc);
        }
    }
}

static void Ash(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "ash clearing";
    int helper = Pick(now, OBJ_EVENT_GFX_WORKER, OBJ_EVENT_GFX_HIKER, OBJ_EVENT_GFX_RUIN_MANIAC);
    LocalSceneActor *a = Pace(scene, helper, 741, 304, 6, t, 4, 2);
    a->dip = 3 * Hop(t, 1, 0.8f);
    if (a->dip > 1) {
        a->effect = LOCAL_DUST;
    }
    if (now.sprites) {
        LocalSceneActor *b = Pokemon(scene, SPECIES_NUMEL, 741, 305, DIR_NORTH, t);
        WalkBothWays(b, 5, 0, t - 1.1f, 4, 2);
    }
}

static void Dunes(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "sand burrows";
    AddActor(scene, OBJ_EVENT_GFX_RUIN_MANIAC, 785, 366, DIR_NORTH)->dip = 3 * Hop(t, 4, 1.5f);
    int species = Pick(now, SPECIES_HIPPOPOTAS, SPECIES_DIGLETT, SPECIES_TRAPINCH);
    for (int i = 0; i < 3; i++) {
        float age = Cycle(t - ((i + now.variant) % 3) * 2, 6);
        if (now.sprites && age < 1.8f) {
            LocalSceneActor *a = Pokemon(scene, species, 783 + 2 * i, 364, DIR_SOUTH, t);
            a->dip = 4 * (1 - Hop(age, 6, 1.8f));
            a->effect = LOCAL_DUST;
        } else if (age > 5 || age < 2.4f) {
            Prop(scene, LOCAL_DUST, 783 + 2 * i, 364, 0);
        }
    }
}

static void Safari(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "bug safari";
    Photograph(scene, 799, 436, t);
    int spotter = Pick(now, OBJ_EVENT_GFX_BUG_CATCHER, OBJ_EVENT_GFX_COLLECTOR, OBJ_EVENT_GFX_SCIENTIST_F);
    LocalSceneActor *a = Pace(scene, spotter, 801, 437, 4, t, 2, 1);
    a->dir = DIR_NORTH;
    if (now.sprites) {
        int species = Pick(now, SPECIES_YANMA, SPECIES_VENONAT, SPECIES_LEDYBA);
        LocalSceneActor *bug = Pokemon(scene, species, 801, 435, DIR_SOUTH, t * 2);
        WalkBothWays(bug, 4, 0, t + 0.5f, 2, 1);
        bug->lift = 7 + 4 * sinf(4 * t);
    }
}

static void SeaBreeze(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "island tailwind";
    int species = Pick(now, SPECIES_SKIPLOOM, SPECIES_HOPPIP, SPECIES_WINGULL);
    for (int i = 0; i < 4; i++) {
        float age = t - (0.5f + 0.3f * now.variant) * i;
        float height = 28 + 8 * sinf(age * 2);
        float x = 700 + 9 * Shuttle(age, 4.5f, 1);
        if (now.sprites) {
            int dir = Cycle(age, 11) < 5.5f ? DIR_EAST : DIR_WEST;
            Pokemon(scene, species, x, 434 + i, dir, age * 2)->lift = height;
        } else {
            Prop(scene, LOCAL_PETALS, x, 434 + i, height);
        }
    }
}

static void Verity(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "lake dash";
    int friend = Pick(now, OBJ_EVENT_GFX_YOUNGSTER, OBJ_EVENT_GFX_LASS, OBJ_EVENT_GFX_SCHOOL_KID_M);
    LocalSceneActor *a = Pace(scene, friend, 82, 852, 6, t, 2, 2);
    if (a->x == 82) {
        a->dir = DIR_NORTH;
    }
    LocalSceneActor *b = Pace(scene, OBJ_EVENT_GFX_SCHOOL_KID_F, 82, 853, 6, t - 0.6f, 2, 2);
    b->lift = 5 * Hop(t - 6.6f, 8, 0.5f);
}

static void Hotel(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "hotel service";
    int guest = Pick(now, OBJ_EVENT_GFX_GENTLEMAN, OBJ_EVENT_GFX_SOCIALITE, OBJ_EVENT_GFX_LADY);
    AddActor(scene, guest, 711, 792, DIR_WEST)->dip = 2 * Hop(t - 3, 10, 0.7f);
    LocalSceneActor *staff = Pace(scene, OBJ_EVENT_GFX_WAITER, 705, 792, 5, t, 2.5f, 2.5f);
    staff->dip = 4 * Hop(t - 2.5f, 10, 1);
    if (Cycle(t, 10) < 3) {
        staff->effect = LOCAL_CRATE;
    }
}

static void Acuity(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "snow trackers";
    int tracker = Pick(now, OBJ_EVENT_GFX_ACE_TRAINER_SNOW_M, OBJ_EVENT_GFX_ACE_TRAINER_SNOW_F, OBJ_EVENT_GFX_SKIER_M);
    LocalSceneActor *a = Pace(scene, tracker, 304, 248, 5, t, 3.5f, 2);
    a->dip = 4 * Hop(t - 3.5f, 5.5f, 1.8f);
    if (now.sprites) {
        LocalSceneActor *b = Pokemon(scene, SPECIES_SNEASEL, 304, 249, DIR_NORTH, t);
        WalkBothWays(b, 5, 0, t + 1, 3.5f, 2);
        b->lift = 4 * Hop(t - 2.5f, 5.5f, 0.6f);
    }
}

static void SpringPath(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "phantom procession";
    int ghost = Pick(now, SPECIES_DUSKULL, SPECIES_MISDREAVUS, SPECIES_GASTLY);
    for (int i = 0; i < 3; i++) {
        float age = t - i * (1 + now.variant * 0.35f);
        float x = 752 + 9 * Shuttle(age, 5.5f, 1);
        float height = 13 + 6 * sinf(age * 2);
        if (!i && now.sprites) {
            Pokemon(scene, ghost, x, 714, Cycle(age, 13) < 6.5f ? DIR_EAST : DIR_WEST, t)->lift = height;
        } else {
            Prop(scene, LOCAL_BEACON, x, 715, height);
        }
    }
}

static void Seabreak(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "petal trail";
    for (int i = 0; i < 3; i++) {
        float age = t - i * 0.8f;
        float z = 475 - Shuttle(age, 5, 1) * 11;
        Prop(scene, LOCAL_PETALS, 910 + i, z, 3 + now.variant * 3);
    }
    if (now.sprites) {
        int species = Pick(now, SPECIES_COMBEE, SPECIES_BEAUTIFLY, SPECIES_HOPPIP);
        LocalSceneActor *a = Pokemon(scene, species, 911, 475, DIR_SOUTH, t * 2);
        WalkBothWays(a, 0, -11, t + 1, 5, 1);
        a->lift = 11 + 4 * sinf(3 * t);
    }
}

static void Workshop(LocalScene *scene, LocalConditions now, float t, BOOL island)
{
    scene->name = island ? "ore shipment" : "forge repairs";
    int x = island ? 106 : 168, z = island ? 503 : 589;
    int foreman = island ? OBJ_EVENT_GFX_SAILOR : OBJ_EVENT_GFX_WORKER;
    LocalSceneActor *a = AddActor(scene, foreman, x + 5, z, DIR_WEST);
    a->dip = 4 * Hop(t, 1.9f, 1.3f);
    if (!island && a->dip > 3.5f) {
        a->effect = LOCAL_SPARKS;
    }
    int helper = Pick(now, OBJ_EVENT_GFX_WORKER, OBJ_EVENT_GFX_BLACK_BELT, OBJ_EVENT_GFX_HIKER);
    LocalSceneActor *b = Pace(scene, helper, x, z, 3, t, 1.8f, 2);
    if (island && Cycle(t, 7.6f) > 3.8f) {
        b->effect = LOCAL_CRATE;
    }
}

static void ForestEdge(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "forest seed hunt";
    LocalSceneActor *a = Pace(scene, OBJ_EVENT_GFX_POKEMON_BREEDER_F, 228, 561, 6, t, 3, 2);
    a->dip = 3 * Hop(t - 3, 5, 1.6f);
    int helper = Pick(now, SPECIES_CHERUBI, SPECIES_BUDEW, SPECIES_PACHIRISU);
    for (int i = 0; i < now.variant + 1; i++) {
        if (now.sprites) {
            Pokemon(scene, helper, 229 + i * 2, 562, DIR_NORTH, t)->lift = 5 * Hop(t - i, 3, 0.6f);
        } else {
            Prop(scene, LOCAL_PETALS, 229 + 2 * i, 562, 1);
        }
    }
}

static void Crater(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "crater watch";
    int expert = Pick(now, OBJ_EVENT_GFX_SCIENTIST_M, OBJ_EVENT_GFX_SCIENTIST_F, OBJ_EVENT_GFX_RUIN_MANIAC);
    LocalSceneActor *a = Pace(scene, expert, 745, 234, 4, t, 3, 3);
    if (Cycle(t, 6) > 3) {
        a->dir = DIR_NORTH;
        a->dip = 3 * Hop(t - 3, 6, 2);
    }
    if (now.sprites) {
        Pokemon(scene, SPECIES_SLUGMA, 746, 232, DIR_SOUTH, t)->effect = LOCAL_DUST;
    }
}

// These islands stay uninhabited. Keep the paths clear of the scripted encounters.
static void Island(LocalScene *scene, LocalConditions now, float t, int map)
{
    if (map == MAP_HEADER_FLOWER_PARADISE) {
        scene->name = "flower dance";
        for (int i = 0; i < 3 + now.variant; i++) {
            float angle = t + CIRCLE * i / (3 + now.variant);
            float x = 911 + 3 * cosf(angle), z = 207 + sinf(angle);
            if (now.sprites) {
                Pokemon(scene, SPECIES_BEAUTIFLY, x, z, sinf(angle) > 0 ? DIR_WEST : DIR_EAST, t * 2)->lift = 7 + 4 * sinf(2 * angle);
            } else {
                Prop(scene, LOCAL_PETALS, x, z, 3);
            }
        }
        return;
    }
    BOOL full = map == MAP_HEADER_FULLMOON_ISLAND;
    scene->name = full ? "dream lights" : "restless shadows";
    for (int i = 0; i < 2 + now.variant; i++) {
        float age = t + 2 * i;
        float x = (full ? 50 : 137) + i * 1.6f;
        if (full) {
            Prop(scene, LOCAL_BEACON, x + 0.4f * sinf(age), 272, 13 + 6 * sinf(2 * age));
        } else if (Cycle(age, 6) < 3.8f) {
            Prop(scene, LOCAL_EYES, x, 271, 11 + 4 * cosf(age));
        }
    }
}

void LocalScenes_PlanPlaces(LocalScene *scene, int map, LocalConditions now, float seconds)
{
    if (map == MAP_HEADER_ROUTE_209) {
        LostTower(scene, now, seconds);
        return;
    }
    if (map == MAP_HEADER_FULLMOON_ISLAND || map == MAP_HEADER_NEWMOON_ISLAND || map == MAP_HEADER_FLOWER_PARADISE) {
        Island(scene, now, seconds, map);
        return;
    }
    if (map == MAP_HEADER_SPRING_PATH) {
        SpringPath(scene, now, seconds);
        return;
    }
    if (now.hour < 7 || now.hour >= 20) {
        return;
    }
    switch (map) {
    case MAP_HEADER_SANDGEM_TOWN:
        Sandgem(scene, now, seconds);
        break;
    case MAP_HEADER_ETERNA_CITY:
        CycleShop(scene, now, seconds);
        break;
    case MAP_HEADER_VEILSTONE_CITY:
        DepartmentStore(scene, now, seconds);
        break;
    case MAP_HEADER_CELESTIC_TOWN:
        Celestic(scene, now, seconds);
        break;
    case MAP_HEADER_FIGHT_AREA:
        FightArea(scene, now, seconds);
        break;
    case MAP_HEADER_SURVIVAL_AREA:
        Battleground(scene, now, seconds);
        break;
    case MAP_HEADER_RESORT_AREA:
        Portrait(scene, now, seconds);
        break;
    case MAP_HEADER_BATTLE_FRONTIER:
        Frontier(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_202:
        Lesson(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_203:
        Race(scene, now, seconds, FALSE);
        break;
    case MAP_HEADER_ROUTE_204_SOUTH:
        Meadow(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_204_NORTH:
        Leapfrog(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_205_SOUTH:
        Picnic(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_205_NORTH:
        Fishing(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_207:
        HillPractice(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_208:
        BerryClass(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_210_SOUTH:
        MilkRun(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_210_NORTH:
        Expedition(scene, now, seconds, FALSE);
        break;
    case MAP_HEADER_ROUTE_211_WEST:
        Meditation(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_211_EAST:
        Survey(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_212_NORTH:
        Mansion(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_212_SOUTH:
        Mud(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_213:
        Beach(scene, now, seconds, FALSE);
        break;
    case MAP_HEADER_ROUTE_214:
        Tunnel(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_215:
        Race(scene, now, seconds, TRUE);
        break;
    case MAP_HEADER_ROUTE_216:
        SkiSchool(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_217:
        Expedition(scene, now, seconds, TRUE);
        break;
    case MAP_HEADER_ROUTE_218:
        Music(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_219:
        Beach(scene, now, seconds, TRUE);
        break;
    case MAP_HEADER_ROUTE_220:
        SwimLanes(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_221:
        Park(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_222:
        FanClub(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_223:
        Shoal(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_224:
        Gratitude(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_225:
        Relay(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_226:
        Trader(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_227:
        Ash(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_228:
        Dunes(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_229:
        Safari(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_230:
        SeaBreeze(scene, now, seconds);
        break;
    case MAP_HEADER_VERITY_LAKEFRONT:
        Verity(scene, now, seconds);
        break;
    case MAP_HEADER_VALOR_LAKEFRONT:
        Hotel(scene, now, seconds);
        break;
    case MAP_HEADER_ACUITY_LAKEFRONT:
        Acuity(scene, now, seconds);
        break;
    case MAP_HEADER_SEABREAK_PATH:
        Seabreak(scene, now, seconds);
        break;
    case MAP_HEADER_FUEGO_IRONWORKS_OUTSIDE:
        Workshop(scene, now, seconds, FALSE);
        break;
    case MAP_HEADER_IRON_ISLAND:
        Workshop(scene, now, seconds, TRUE);
        break;
    case MAP_HEADER_ETERNA_FOREST_OUTSIDE:
        ForestEdge(scene, now, seconds);
        break;
    case MAP_HEADER_STARK_MOUNTAIN_OUTSIDE:
        Crater(scene, now, seconds);
        break;
    }
}
