#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/map_object.h"
#include "constants/overworld_weather.h"
#include "generated/abilities.h"
#include "generated/map_headers.h"
#include "generated/pokemon_types.h"
#include "generated/species.h"

#include "port/gameplay/follower_world.h"
#include "port/gameplay/wild_activity.h"
#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_foraging.h"
#include "port/gameplay/wild_herds.h"
#include "port/gameplay/wild_nest.h"
#include "port/gameplay/wild_play.h"
#include "port/gameplay/wild_quirks.h"
#include "port/gameplay/wild_reactions.h"
#include "port/gameplay/wild_terrain.h"
#include "port/gameplay/wild_territory.h"
#include "port/gameplay/wild_tracks.h"
#include "port/gameplay/wild_visitors.h"
#include "port/gameplay/wild_weather.h"

#include "res/pokemon/species_footprint_types.h"

static int Sleepers(int species, enum TimeOfDay time, BOOL cave)
{
    int count = 0;
    for (int roll = 0; roll < 100; roll++) {
        count += WildBehavior_IsBedtime(species, time, cave, roll) != FALSE;
    }
    // A roll of 100 is a Pokemon that never sleeps (Insomnia).
    assert(!WildBehavior_IsBedtime(species, time, cave, 100));
    return count;
}

static int ActivityDuration(int kind, int multiplier)
{
    WildActivity activity = { .kind = kind };
    int ticks = 0, steps = 0;
    BOOL pair = (kind >= WILD_ACTIVITY_GREET && kind <= WILD_ACTIVITY_MIMIC) || WildActivity_IsChallenge(kind)
        || kind == WILD_ACTIVITY_TEND || kind == WILD_ACTIVITY_PROTECT || kind == WILD_ACTIVITY_FEED || kind == WILD_ACTIVITY_RACE;
    BOOL responded = FALSE;
    while (activity.kind) {
        BOOL waiting = WildActivity_AwaitingCall(&activity);
        const WildActivityStep *step = WildActivity_Advance(&activity, multiplier);
        BOOL duet = kind == WILD_ACTIVITY_MIMIC || kind == WILD_ACTIVITY_DUET;
        assert(waiting == (duet && step && (step->first == WILD_GESTURE_CALL || step->second == WILD_GESTURE_CALL || step->second == WILD_GESTURE_COPY)));
        if (step != NULL) {
            assert(activity.step == ++steps && step->ticks > 0);
            assert(step->first <= WILD_GESTURE_RACE && step->second <= WILD_GESTURE_RACE);
            if (!pair) {
                assert(step->first != WILD_GESTURE_COPY && step->first != WILD_GESTURE_RACE && step->second == WILD_GESTURE_WAIT);
            }
            if (!pair && kind < WILD_ACTIVITY_WATCH) {
                assert(step->first != WILD_GESTURE_FACE && step->first != WILD_GESTURE_COPY && step->first <= WILD_GESTURE_DASH);
                assert(step->second == WILD_GESTURE_WAIT);
            }
            if (WildActivity_IsResponse(kind)) {
                assert(step->first != WILD_GESTURE_COPY && step->second == WILD_GESTURE_WAIT);
            }
            responded |= step->second != WILD_GESTURE_WAIT;
        }
        assert(ticks++ < 6 * 30 * multiplier);
    }
    assert(steps > 0 && activity.ticks == 0 && activity.step == 0);
    assert(responded == pair);
    return ticks - 1;
}

static void TestQuirks(void)
{
    assert(WildQuirks_Raining(OVERWORLD_WEATHER_RAINING));
    assert(WildQuirks_Raining(OVERWORLD_WEATHER_THUNDERSTORM));
    assert(!WildQuirks_Raining(OVERWORLD_WEATHER_SNOWING));
    assert(WildQuirks_Moonlit(MAP_HEADER_MT_CORONET_2F, OVERWORLD_WEATHER_CLEAR, TIMEOFDAY_NIGHT));
    assert(WildQuirks_Moonlit(MAP_HEADER_ROUTE_211_WEST, OVERWORLD_WEATHER_CLEAR, TIMEOFDAY_LATE_NIGHT));
    assert(!WildQuirks_Moonlit(MAP_HEADER_ROUTE_211_EAST, OVERWORLD_WEATHER_CLOUDY, TIMEOFDAY_NIGHT));
    assert(!WildQuirks_Moonlit(MAP_HEADER_MT_CORONET_1F_SOUTH, OVERWORLD_WEATHER_CLEAR, TIMEOFDAY_TWILIGHT));
    assert(!WildQuirks_Moonlit(MAP_HEADER_ROUTE_203, OVERWORLD_WEATHER_CLEAR, TIMEOFDAY_NIGHT));
    assert(WildQuirks_Snow(MAP_HEADER_ROUTE_217, OVERWORLD_WEATHER_CLEAR));
    assert(WildQuirks_Snow(MAP_HEADER_ROUTE_203, OVERWORLD_WEATHER_BLIZZARD));
    assert(!WildQuirks_Snow(MAP_HEADER_ROUTE_203, OVERWORLD_WEATHER_CLEAR));
    assert(!WildQuirks_Habit(SPECIES_DELIBIRD, FALSE, TIMEOFDAY_DAY, FALSE));
    assert(WildQuirks_Habit(SPECIES_DELIBIRD, FALSE, TIMEOFDAY_DAY, TRUE) == WILD_ACTIVITY_PARCEL);
    assert(WildQuirks_Habit(SPECIES_SWINUB, FALSE, TIMEOFDAY_DAY, TRUE) == WILD_ACTIVITY_SNUFFLE);
    assert(!WildQuirks_Habit(SPECIES_SWINUB, TRUE, TIMEOFDAY_DAY, TRUE));
    assert(!WildQuirks_Habit(SPECIES_VOLBEAT, FALSE, TIMEOFDAY_DAY, FALSE));
    assert(WildQuirks_Habit(SPECIES_VOLBEAT, FALSE, TIMEOFDAY_TWILIGHT, FALSE) == WILD_ACTIVITY_FIREFLY);
    assert(WildQuirks_Habit(SPECIES_MAGIKARP, TRUE, TIMEOFDAY_DAY, FALSE) == WILD_ACTIVITY_FLOP);
    assert(!WildQuirks_Habit(SPECIES_MAGIKARP, FALSE, TIMEOFDAY_DAY, FALSE));

    static const struct {
        int species;
        enum WildActivityKind activity;
    } habits[] = {
        { SPECIES_ZUBAT, WILD_ACTIVITY_SONAR },
        { SPECIES_DRIFLOON, WILD_ACTIVITY_DRIFT },
        { SPECIES_BRONZOR, WILD_ACTIVITY_MIRROR },
        { SPECIES_CROAGUNK, WILD_ACTIVITY_CROAK },
        { SPECIES_BUNEARY, WILD_ACTIVITY_THUMP },
        { SPECIES_BIDOOF, WILD_ACTIVITY_GNAW },
        { SPECIES_KRICKETUNE, WILD_ACTIVITY_CONDUCT },
        { SPECIES_CHINGLING, WILD_ACTIVITY_CHIME },
        { SPECIES_VOLBEAT, WILD_ACTIVITY_FIREFLY },
        { SPECIES_COMBEE, WILD_ACTIVITY_FIGURE_EIGHT },
        { SPECIES_WOOPER, WILD_ACTIVITY_SWAY },
        { SPECIES_SPINDA, WILD_ACTIVITY_STUMBLE },
        { SPECIES_MEDITITE, WILD_ACTIVITY_MEDITATE },
        { SPECIES_ZIGZAGOON, WILD_ACTIVITY_ZIGZAG },
        { SPECIES_HOUNDOUR, WILD_ACTIVITY_HOWL },
        { SPECIES_SHUCKLE, WILD_ACTIVITY_WITHDRAW },
        { SPECIES_PIKACHU, WILD_ACTIVITY_STATIC },
        { SPECIES_MIME_JR, WILD_ACTIVITY_MIME },
        { SPECIES_GIBLE, WILD_ACTIVITY_CHOMP },
    };
    for (int i = 0; i < NELEMS(habits); i++) {
        assert(WildQuirks_Habit(habits[i].species, FALSE, TIMEOFDAY_TWILIGHT, FALSE) == habits[i].activity);
    }
    assert(WildQuirks_Habit(SPECIES_WOOPER, TRUE, TIMEOFDAY_DAY, FALSE) == WILD_ACTIVITY_SWAY);
    assert(!WildQuirks_Habit(SPECIES_KRICKETUNE, FALSE, TIMEOFDAY_DAY, FALSE));
    assert(!WildQuirks_Habit(SPECIES_HOUNDOUR, FALSE, TIMEOFDAY_MORNING, FALSE));
    assert(!WildQuirks_Habit(SPECIES_STARLY, FALSE, TIMEOFDAY_DAY, FALSE));

    WildActivity idle = { 0 };
    assert(!WildQuirks_Pose(SPECIES_HAUNTER, 180, &idle, 1).alpha);
    int last = 31, faintest = 31;
    for (int t = 0; t <= 360; t++) {
        int alpha = WildQuirks_Pose(SPECIES_GASTLY, t, &idle, 1).alpha;
        assert(alpha >= 6 && alpha <= 31 && abs(last - alpha) <= 1);
        if (alpha < faintest) {
            faintest = alpha;
        }
        last = alpha;
    }
    assert(faintest < 12 && last == 31);

    // Every solo script can finish at either speed, without leaving a pose behind.
    int accents = 0;
    for (int kind = WILD_ACTIVITY_HEADACHE; kind < WILD_ACTIVITY_COUNT; kind++) {
        WildActivity half = { .kind = kind }, full = half;
        while (half.kind) {
            WildActivity_Advance(&half, 1);
            WildActivity_Advance(&full, 2);
            WildPose a = WildQuirks_Pose(SPECIES_PSYDUCK, 0, &half, 1);
            WildPose b = WildQuirks_Pose(SPECIES_PSYDUCK, 0, &full, 2);
            assert(a.progress >= 0 && a.progress <= 1 && a.progress == b.progress);
            assert(a.width > -1 && a.height > -1 && a.angle == b.angle && a.y == b.y && a.still == b.still);
            assert(a.accent == b.accent);
            accents |= 1 << a.accent;
            if (kind == WILD_ACTIVITY_HEADACHE && half.step == 3) {
                assert(a.still && a.accent == WILD_ACCENT_HANDS && a.height <= 0);
            }
            if (!half.kind) {
                assert(!a.still && !a.width && !a.height && !a.angle && !a.accent && !a.x && !a.y);
            }
            WildActivity_Advance(&full, 2);
        }
        assert(!full.kind);
    }
    assert(accents == (1 << (WILD_ACCENT_HANDS + 1)) - 1);
}

static void TestActivities(void)
{
    assert(WildActivity_Habit(SPECIES_PONYTA, FALSE) == WILD_ACTIVITY_GRAZE);
    assert(WildActivity_Habit(SPECIES_STARLY, FALSE) == WILD_ACTIVITY_PECK);
    assert(WildActivity_Habit(SPECIES_NOSEPASS, FALSE) == WILD_ACTIVITY_NORTH);
    assert(WildActivity_Habit(SPECIES_BUIZEL, FALSE) == WILD_ACTIVITY_DART);
    assert(WildActivity_Habit(SPECIES_BUIZEL, TRUE) == WILD_ACTIVITY_SPLASH);
    assert(WildActivity_Habit(SPECIES_PSYDUCK, TRUE) == WILD_ACTIVITY_HEADACHE);
    assert(WildActivity_Habit(SPECIES_MACHOP, TRUE) == WILD_ACTIVITY_NONE);
    assert(WildActivity_Habit(SPECIES_NONE, FALSE) == WILD_ACTIVITY_NONE);

    BOOL swap;
    assert(WildActivity_Meeting(SPECIES_BIDOOF, SPECIES_BUDEW, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_GREET);
    assert(WildActivity_Meeting(SPECIES_SHINX, SPECIES_SHINX, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_TAG);
    assert(WildActivity_Meeting(SPECIES_MACHOKE, SPECIES_MACHOP, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_SPAR);
    assert(WildActivity_Meeting(SPECIES_KRICKETOT, SPECIES_KRICKETUNE, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_GREET);
    assert(WildActivity_Meeting(SPECIES_KRICKETOT, SPECIES_KRICKETUNE, TIMEOFDAY_TWILIGHT, &swap) == WILD_ACTIVITY_DUET);
    assert(WildActivity_Meeting(SPECIES_CHATOT, SPECIES_SHELLOS, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_MIMIC && swap);
    assert(WildActivity_Meeting(SPECIES_SHELLOS, SPECIES_CHATOT, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_MIMIC && !swap);
    assert(WildActivity_Meeting(SPECIES_LUXIO, SPECIES_BIDOOF, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_HUNT && !swap);
    assert(WildActivity_Meeting(SPECIES_BIDOOF, SPECIES_LUXIO, TIMEOFDAY_DAY, &swap) == WILD_ACTIVITY_HUNT && swap);

    assert(FollowerWorld_Meeting(SPECIES_SHINX, SPECIES_SHINX, 3, FALSE) == FOLLOWER_PLAY);
    assert(FollowerWorld_Meeting(SPECIES_LUXRAY, SPECIES_SHINX, 5, FALSE) == FOLLOWER_KIN);
    assert(FollowerWorld_Meeting(SPECIES_LUXRAY, SPECIES_SHINX, 6, FALSE) == FOLLOWER_IDLE);
    assert(FollowerWorld_Meeting(SPECIES_BUDEW, SPECIES_BIDOOF, 2, FALSE) == FOLLOWER_GREET);
    assert(FollowerWorld_Meeting(SPECIES_BIDOOF, SPECIES_LUXIO, 4, FALSE) == FOLLOWER_CAUTION);
    assert(FollowerWorld_Meeting(SPECIES_WURMPLE, SPECIES_STARLY, 4, FALSE) == FOLLOWER_CAUTION);
    assert(FollowerWorld_Meeting(SPECIES_STARLY, SPECIES_WURMPLE, 2, FALSE) == FOLLOWER_IDLE);
    assert(FollowerWorld_Meeting(SPECIES_SHINX, SPECIES_SHINX, 3, TRUE) == FOLLOWER_CAUTION);
    for (int kind = 1; kind < WILD_ACTIVITY_COUNT; kind++) {
        assert(2 * ActivityDuration(kind, 1) == ActivityDuration(kind, 2));
    }
}

// Run a complete routine so the events stay in sync with the gestures.
static void ExpectEvent(int kind, int expected)
{
    WildActivity activity = { .kind = kind };
    int count = 0;
    while (activity.kind) {
        const WildActivityStep *step = WildActivity_Advance(&activity, 1);
        if (step != NULL) {
            for (int i = 0; i < 2; i++) {
                int event = i ? step->secondEvent : step->firstEvent;
                if (event != WILD_EVENT_NONE) {
                    assert(event == expected);
                    assert((i ? step->second : step->first) != WILD_GESTURE_WAIT);
                    count++;
                }
            }
        }
    }
    assert(count == (expected != WILD_EVENT_NONE));
}

static void TestReactions(void)
{
    ExpectEvent(WILD_ACTIVITY_TAG, WILD_EVENT_PLAY);
    ExpectEvent(WILD_ACTIVITY_HUNT, WILD_EVENT_ALARM);
    ExpectEvent(WILD_ACTIVITY_CHALLENGE, WILD_EVENT_ALARM);
    ExpectEvent(WILD_ACTIVITY_STANDOFF, WILD_EVENT_ALARM);
    ExpectEvent(WILD_ACTIVITY_TEND, WILD_EVENT_CALL);
    ExpectEvent(WILD_ACTIVITY_PROTECT, WILD_EVENT_ALARM);
    ExpectEvent(WILD_ACTIVITY_FEED, WILD_EVENT_CALL);
    ExpectEvent(WILD_ACTIVITY_MIMIC, WILD_EVENT_CALL);
    ExpectEvent(WILD_ACTIVITY_DUET, WILD_EVENT_CALL);
    ExpectEvent(WILD_ACTIVITY_SPLASH, WILD_EVENT_SPLASH);
    ExpectEvent(WILD_ACTIVITY_RACE, WILD_EVENT_SPLASH);
    ExpectEvent(WILD_ACTIVITY_SNUFFLE, WILD_EVENT_RUSTLE);
    ExpectEvent(WILD_ACTIVITY_MOON_DANCE, WILD_EVENT_PLAY);
    ExpectEvent(WILD_ACTIVITY_RAIN_SWIM, WILD_EVENT_SPLASH);
    ExpectEvent(WILD_ACTIVITY_INVESTIGATE, WILD_EVENT_RUSTLE);
    ExpectEvent(WILD_ACTIVITY_STARTLE, WILD_EVENT_ALARM);
    ExpectEvent(WILD_ACTIVITY_ANSWER, WILD_EVENT_CALL);
    ExpectEvent(WILD_ACTIVITY_JOIN, WILD_EVENT_PLAY);
    ExpectEvent(WILD_ACTIVITY_SPLASH_BACK, WILD_EVENT_SPLASH);
    ExpectEvent(WILD_ACTIVITY_FLINCH, WILD_EVENT_NONE);
    ExpectEvent(WILD_ACTIVITY_WATCH, WILD_EVENT_NONE);
    ExpectEvent(WILD_ACTIVITY_DART, WILD_EVENT_NONE);

    assert(WildReactions_Choose(WILD_EVENT_BERRY, SPECIES_PACHIRISU, SPECIES_STARLY, FALSE, FALSE, 7) == WILD_ACTIVITY_INVESTIGATE);
    assert(WildReactions_Choose(WILD_EVENT_TREE, SPECIES_AIPOM, SPECIES_BUNEARY, FALSE, FALSE, 2) == WILD_ACTIVITY_INVESTIGATE);
    assert(WildReactions_Choose(WILD_EVENT_TREE, SPECIES_AIPOM, SPECIES_MARILL, FALSE, TRUE, 2) == WILD_ACTIVITY_WATCH);
    assert(WildReactions_Choose(WILD_EVENT_ALARM, SPECIES_STARLY, SPECIES_BUNEARY, FALSE, FALSE, 5) == WILD_ACTIVITY_STARTLE);
    assert(WildReactions_Choose(WILD_EVENT_ALARM, SPECIES_STARLY, SPECIES_LUXIO, FALSE, FALSE, 2) == WILD_ACTIVITY_WATCH);
    assert(WildReactions_Choose(WILD_EVENT_ALARM, SPECIES_STARLY, SPECIES_BIDOOF, FALSE, FALSE, 5) == WILD_ACTIVITY_NONE);
    assert(WildReactions_Choose(WILD_EVENT_BATTLE, SPECIES_NONE, SPECIES_BIDOOF, FALSE, FALSE, 5) == WILD_ACTIVITY_STARTLE);
    assert(WildReactions_Choose(WILD_EVENT_CALL, SPECIES_KRICKETOT, SPECIES_KRICKETUNE, FALSE, FALSE, 6) == WILD_ACTIVITY_ANSWER);
    assert(WildReactions_Choose(WILD_EVENT_CALL, SPECIES_HOOTHOOT, SPECIES_CHATOT, FALSE, FALSE, 6) == WILD_ACTIVITY_ANSWER);
    assert(WildReactions_Choose(WILD_EVENT_PLAY, SPECIES_SHINX, SPECIES_SHINX, FALSE, FALSE, 4) == WILD_ACTIVITY_JOIN);
    assert(WildReactions_Choose(WILD_EVENT_PLAY, SPECIES_SHINX, SPECIES_LUXIO, FALSE, FALSE, 4) == WILD_ACTIVITY_NONE);
    assert(WildReactions_Choose(WILD_EVENT_PLAY, SPECIES_SHINX, SPECIES_BIDOOF, TRUE, FALSE, 4) == WILD_ACTIVITY_JOIN);
    assert(WildReactions_Choose(WILD_EVENT_SPLASH, SPECIES_BUIZEL, SPECIES_MAGIKARP, FALSE, TRUE, 3) == WILD_ACTIVITY_SPLASH_BACK);
    assert(WildReactions_Choose(WILD_EVENT_SPLASH, SPECIES_BUIZEL, SPECIES_BUIZEL, FALSE, FALSE, 3) == WILD_ACTIVITY_WATCH);
    assert(WildReactions_Choose(WILD_EVENT_THUNDER, SPECIES_NONE, SPECIES_STARLY, FALSE, FALSE, 3) == WILD_ACTIVITY_FLINCH);
    assert(WildReactions_Choose(WILD_EVENT_RUSTLE, SPECIES_STARLY, SPECIES_BIDOOF, FALSE, FALSE, 4) == WILD_ACTIVITY_WATCH);
    for (int event = WILD_EVENT_NONE; event <= WILD_EVENT_RUSTLE; event++) {
        assert(WildReactions_Choose(event, SPECIES_STARLY, SPECIES_STARLY, TRUE, FALSE, 8) == WILD_ACTIVITY_NONE);
    }
}

static void TestNesting(void)
{
    assert(WildNest_Material(SPECIES_STARAVIA, FALSE) == WILD_NEST_TWIGS);
    assert(WildNest_Material(SPECIES_BIBAREL, TRUE) == WILD_NEST_TWIGS);
    assert(WildNest_Material(SPECIES_ROSELIA, TRUE) == WILD_NEST_GRASS);
    assert(!WildNest_Material(SPECIES_ROSELIA, FALSE));
    for (int rate = 1; rate <= 2; rate++) {
        WildNest nest = { .x = 5, .z = 6, .material = WILD_NEST_GRASS };
        assert(!WildNest_Near(&nest, 5, 6));
        for (int layer = 0; layer < WILD_NEST_LAYERS; layer++) {
            assert(WildNest_Busy(&nest));
            assert(WildNest_Advance(&nest, TRUE, rate) == NEST_STEP_OUT);
            assert(WildNest_Advance(&nest, FALSE, rate) == NEST_COLLECT);
            for (int i = 1; i < 18 * rate; i++) {
                assert(WildNest_Advance(&nest, FALSE, rate) == NEST_WAIT);
            }
            assert(WildNest_Advance(&nest, FALSE, rate) == NEST_STEP_HOME);
            assert(WildNest_Advance(&nest, FALSE, rate) == NEST_STEP_HOME);
            assert(WildNest_Advance(&nest, TRUE, rate) == NEST_PLACE);
            for (int i = 1; i < 18 * rate; i++) {
                assert(WildNest_Advance(&nest, TRUE, rate) == NEST_WAIT);
            }
            assert(nest.layers == layer);
            assert(WildNest_Advance(&nest, TRUE, rate) == (layer == WILD_NEST_LAYERS - 1 ? NEST_SETTLE : NEST_WAIT));
            assert(nest.layers == layer + 1);
            while (nest.ticks > 1) {
                assert(WildNest_Advance(&nest, TRUE, rate) == NEST_WAIT);
            }
        }
        assert(WildNest_Near(&nest, 6, 5) && !WildNest_Near(&nest, 6, 4));
        assert(WildNest_Advance(&nest, TRUE, rate) == NEST_STEP_OUT);
        assert(!WildNest_Busy(&nest));
        for (int i = 1; i < 6 * 30 * rate; i++) {
            assert(WildNest_Advance(&nest, FALSE, rate) == NEST_FREE);
        }
        assert(WildNest_Advance(&nest, FALSE, rate) == NEST_STEP_HOME);
        assert(WildNest_Advance(&nest, TRUE, rate) == NEST_SETTLE);
        assert(nest.layers == WILD_NEST_LAYERS);

        // A Berry can only be offered at home, within a youngster's reach.
        assert(!WildNest_FeedPriority(&nest, 1, 5, 7));
        WildNest_Recall(&nest);
        nest.berry = 13;
        assert(!WildNest_FeedPriority(&nest, 1, 5, 7));
        assert(WildNest_Advance(&nest, TRUE, rate) == NEST_SETTLE);
        assert(!WildNest_FeedPriority(&nest, 1, 5, 9));
        assert(WildNest_FeedPriority(&nest, 1, 5, 7) > WildNest_FeedPriority(&nest, 2, 5, 8));
        WildNest_Fed(&nest, 1, rate);
        assert(!nest.berry && nest.feedTicks == 24 * 30 * rate);
        nest.berry = 13;
        assert(WildNest_FeedPriority(&nest, 2, 5, 7) > WildNest_FeedPriority(&nest, 1, 5, 7));
        WildNest_Recall(&nest);
        assert(!nest.berry && nest.layers == WILD_NEST_LAYERS);
        nest.berry = 13;
        assert(WildNest_Advance(&nest, TRUE, rate) == NEST_SETTLE);
        for (int i = 1; i < 5 * 30 * rate; i++) {
            assert(WildNest_Advance(&nest, TRUE, rate) == NEST_WAIT);
        }
        assert(WildNest_Advance(&nest, TRUE, rate) == NEST_STEP_OUT && !nest.berry);

        // A threat interrupts a delivery. Gather the bundle again after returning.
        nest.layers = 1;
        nest.phase = WILD_NEST_WEAVE;
        WildNest_Recall(&nest);
        assert(WildNest_Advance(&nest, FALSE, rate) == NEST_STEP_HOME);
        assert(WildNest_Advance(&nest, TRUE, rate) == NEST_WAIT);
        assert(nest.phase == WILD_NEST_FETCH && nest.layers == 1);
    }
}

static void TestFamilies(void)
{
    assert(WildHerd_IsYoung(SPECIES_BIBAREL, SPECIES_BIDOOF));
    assert(WildHerd_IsYoung(SPECIES_LUXRAY, SPECIES_SHINX));
    assert(WildHerd_IsYoung(SPECIES_LUXRAY, SPECIES_LUXIO));
    assert(!WildHerd_IsYoung(SPECIES_STARLY, SPECIES_STARAVIA));
    assert(!WildHerd_IsYoung(SPECIES_STARLY, SPECIES_STARLY));
    assert(!WildHerd_IsYoung(SPECIES_LUXIO, SPECIES_STARLY));
    assert(!WildHerd_IsYoung(SPECIES_GALLADE, SPECIES_GARDEVOIR));
    assert(WildActivity_Hunts(SPECIES_LUXIO, SPECIES_BIDOOF));
    assert(!WildActivity_Hunts(SPECIES_LUXIO, SPECIES_SHINX));

    // The parent closes the gap first, then prefers the exposed side.
    assert(WildHerd_ProtectionScore(TRUE, 1, 2) > WildHerd_ProtectionScore(TRUE, 2, 1));
    assert(WildHerd_ProtectionScore(TRUE, 1, 2) > WildHerd_ProtectionScore(TRUE, 1, 4));
    // The youngster moves away from danger, preferring to stay beside the parent.
    assert(WildHerd_ProtectionScore(FALSE, 2, 3) > WildHerd_ProtectionScore(FALSE, 1, 2));
    assert(WildHerd_ProtectionScore(FALSE, 1, 3) > WildHerd_ProtectionScore(FALSE, 3, 3));
}

static BOOL PatrolTile(void *user, int x, int z)
{
    const char **rows = user;
    return x >= 0 && x < 5 && z >= 0 && z < 5 && rows[z][x] == '.';
}

static void TestTerritories(void)
{
    for (int species = SPECIES_NONE; species < SPECIES_EGG; species++) {
        if (WildTerritory_Radius(species)) {
            assert(WildBehavior_Get(species).temper == WILD_TEMPER_AGGRESSIVE);
        }
    }
    assert(!WildTerritory_Radius(SPECIES_SHINX));
    assert(WildTerritory_Radius(SPECIES_LUXIO) == 2);
    assert(WildTerritory_Radius(SPECIES_GYARADOS) == 3);
    assert(WildTerritory_Challenge(SPECIES_LUXIO, SPECIES_STARLY, 20, 25, FALSE) == WILD_ACTIVITY_CHALLENGE);
    assert(WildTerritory_Challenge(SPECIES_LUXIO, SPECIES_PURUGLY, 20, 19, FALSE) == WILD_ACTIVITY_CHALLENGE);
    assert(WildTerritory_Challenge(SPECIES_LUXIO, SPECIES_PURUGLY, 20, 20, FALSE) == WILD_ACTIVITY_STANDOFF);
    assert(!WildTerritory_Challenge(SPECIES_LUXIO, SPECIES_SHINX, 20, 10, FALSE));
    assert(!WildTerritory_Challenge(SPECIES_LUXIO, SPECIES_LUXIO, 20, 20, TRUE));
    assert(!WildTerritory_Challenge(SPECIES_STARLY, SPECIES_BIDOOF, 20, 5, FALSE));

    const char *patch[] = { "##.##", "#....", ".....", "#....", "#####" };
    for (int seed = 0; seed < 8; seed++) {
        WildTerritory area = WildTerritory_Plan(2, 2, 2, seed, PatrolTile, patch);
        assert(area.left == 1 && area.right == 4 && area.top == 1 && area.bottom == 3);
        assert(WildTerritory_Contains(&area, 2, 2) && !WildTerritory_Contains(&area, 0, 2));
        int visited = 0;
        for (int i = 0; i < 4; i++) {
            int x, z;
            WildTerritory_Target(&area, &x, &z);
            assert(WildTerritory_Contains(&area, x, z) && PatrolTile(patch, x, z));
            visited |= 1 << area.corner;
            WildTerritory_Advance(&area);
        }
        assert(visited == 15 && area.corner == (seed & 3));
    }

    patch[1] = patch[3] = "#####";
    WildTerritory bank = WildTerritory_Plan(2, 2, 3, 0, PatrolTile, patch);
    assert(bank.left == 0 && bank.right == 4 && bank.top == bank.bottom);
    for (int i = 0; i < 6; i++) {
        int x, z;
        WildTerritory_Target(&bank, &x, &z);
        assert(x == (i % 2 ? 4 : 0) && z == 2);
        WildTerritory_Advance(&bank);
    }
    patch[2] = "##.##";
    assert(!WildTerritory_Plan(2, 2, 2, 0, PatrolTile, patch).turn);
    assert(!WildTerritory_Plan(0, 0, 2, 0, PatrolTile, patch).turn);
    patch[0] = "#####";
    patch[1] = "##.##";
    assert(!WildTerritory_Plan(2, 2, 2, 0, PatrolTile, patch).turn); // Just two connected tiles.
    patch[3] = "##.##";
    WildTerritory lane = WildTerritory_Plan(2, 2, 2, 5, PatrolTile, patch);
    assert(lane.left == lane.right && lane.top == 1 && lane.bottom == 3);
}

static void TestWeather(void)
{
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_CLEAR, TYPE_FIRE, TYPE_FIRE, ABILITY_NONE, TRUE, FALSE) == WILD_ACTIVITY_NONE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_RAINING, TYPE_FIRE, TYPE_FIRE, ABILITY_NONE, FALSE, FALSE) == WILD_ACTIVITY_BRACE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_RAINING, TYPE_NORMAL, TYPE_FLYING, ABILITY_NONE, TRUE, FALSE) == WILD_ACTIVITY_BRACE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_RAINING, TYPE_NORMAL, TYPE_NORMAL, ABILITY_NONE, FALSE, FALSE) == WILD_ACTIVITY_NONE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_HEAVY_RAIN, TYPE_NORMAL, TYPE_NORMAL, ABILITY_NONE, FALSE, FALSE) == WILD_ACTIVITY_BRACE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_HEAVY_RAIN, TYPE_NORMAL, TYPE_WATER, ABILITY_NONE, TRUE, FALSE) == WILD_ACTIVITY_RAIN_PLAY);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_RAINING, TYPE_WATER, TYPE_WATER, ABILITY_NONE, FALSE, TRUE) == WILD_ACTIVITY_RAIN_SWIM);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_RAINING, TYPE_GRASS, TYPE_POISON, ABILITY_NONE, TRUE, FALSE) == WILD_ACTIVITY_SOAK);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_RAINING, TYPE_BUG, TYPE_BUG, ABILITY_DRY_SKIN, FALSE, FALSE) == WILD_ACTIVITY_SOAK);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_THUNDERSTORM, TYPE_WATER, TYPE_ELECTRIC, ABILITY_NONE, FALSE, TRUE) == WILD_ACTIVITY_CHARGE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_THUNDERSTORM, TYPE_GROUND, TYPE_ROCK, ABILITY_LIGHTNING_ROD, FALSE, FALSE) == WILD_ACTIVITY_CHARGE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_SNOWING, TYPE_ICE, TYPE_ICE, ABILITY_NONE, FALSE, FALSE) == WILD_ACTIVITY_FLURRY);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_BLIZZARD, TYPE_NORMAL, TYPE_NORMAL, ABILITY_SNOW_CLOAK, FALSE, FALSE) == WILD_ACTIVITY_FLURRY);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_HEAVY_SNOW, TYPE_NORMAL, TYPE_NORMAL, ABILITY_NONE, FALSE, FALSE) == WILD_ACTIVITY_BRACE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_HAILING, TYPE_WATER, TYPE_WATER, ABILITY_NONE, TRUE, TRUE) == WILD_ACTIVITY_NONE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_SANDSTORM, TYPE_BUG, TYPE_STEEL, ABILITY_NONE, TRUE, FALSE) == WILD_ACTIVITY_NONE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_SANDSTORM, TYPE_NORMAL, TYPE_NORMAL, ABILITY_NONE, FALSE, FALSE) == WILD_ACTIVITY_BRACE);
    assert(WildWeather_Reaction(OVERWORLD_WEATHER_FOG, TYPE_NORMAL, TYPE_FLYING, ABILITY_NONE, TRUE, FALSE) == WILD_ACTIVITY_LISTEN);
}

static enum WildPathTile Probe(void *user, int x, int z)
{
    const char **rows = user;
    if (x < 0 || z < 0 || z >= 3 || x >= (int)strlen(rows[z]) || rows[z][x] == '#') {
        return WILD_TILE_BLOCKED;
    }
    return rows[z][x] == 'T' ? WILD_TILE_TARGET : WILD_TILE_OPEN;
}

static void TestEnvironmentalPlay(void)
{
    assert(WildPlay_Choose(SPECIES_BUIZEL, TYPE_WATER, TYPE_WATER) == WILD_PLAY_PUDDLE);
    assert(WildPlay_Choose(SPECIES_FLOATZEL, TYPE_WATER, TYPE_WATER) == WILD_PLAY_PUDDLE);
    assert(WildPlay_Choose(SPECIES_PONYTA, TYPE_FIRE, TYPE_FIRE) == WILD_PLAY_ROLL);
    assert(WildPlay_Choose(SPECIES_RAPIDASH, TYPE_FIRE, TYPE_FIRE) == WILD_PLAY_ROLL);
    assert(WildPlay_Choose(SPECIES_WURMPLE, TYPE_BUG, TYPE_BUG) == WILD_PLAY_CLIMB);
    assert(WildPlay_Choose(SPECIES_SKORUPI, TYPE_POISON, TYPE_BUG) == WILD_PLAY_CLIMB);
    assert(WildPlay_Choose(SPECIES_PSYDUCK, TYPE_WATER, TYPE_WATER) == WILD_PLAY_NONE);

    for (int delta = 1; delta <= 2; delta++) {
        for (int kind = WILD_PLAY_PUDDLE; kind <= WILD_PLAY_CLIMB; kind++) {
            WildPlay play = { .kind = kind, .facing = DIR_NORTH };
            int hops = 0, splashes = 0, rustles = 0;
            enum WildPlayBeat beat;
            do {
                beat = WildPlay_Advance(&play, delta);
                assert(play.age <= 198);
                if (beat == PLAY_HOP) {
                    assert(hops == splashes);
                    hops++;
                } else if (beat == PLAY_SPLASH) {
                    assert(hops == splashes + 1 && play.impact == play.age);
                    splashes++;
                } else if (beat == PLAY_RUSTLE) {
                    assert(play.impact == play.age);
                    rustles++;
                }
                WildPlayPose pose = WildPlay_Pose(&play);
                if (kind == WILD_PLAY_ROLL && play.age == 84) {
                    assert(pose.angle > 25000 && pose.x < 0);
                }
                if (kind == WILD_PLAY_CLIMB && play.age == 100) {
                    assert(pose.y >= 34 && pose.z < 0);
                }
                if (beat == PLAY_DONE) {
                    assert(!pose.x && !pose.y && !pose.z && !pose.angle);
                }
            } while (beat != PLAY_DONE);
            assert(hops == splashes && hops == (kind == WILD_PLAY_PUDDLE ? 3 : 0));
            assert(rustles == (kind == WILD_PLAY_ROLL ? 3 : kind == WILD_PLAY_CLIMB ? 1 : 0));
            assert(play.age == (kind == WILD_PLAY_ROLL ? 168 : kind == WILD_PLAY_CLIMB ? 198 : 160));
        }
    }
}

static void TestForaging(void)
{
    assert(WildForaging_Interest(SPECIES_PACHIRISU) == WILD_FORAGER_TREES);
    assert(WildForaging_Interest(SPECIES_AMBIPOM) == WILD_FORAGER_TREES);
    assert(WildForaging_Interest(SPECIES_STARAVIA) == WILD_FORAGER_BERRIES);
    assert(WildForaging_Interest(SPECIES_MAGIKARP) == WILD_FORAGER_NONE);
    assert(WildTerrain_IsTreeMaterial("conttree2_t"));
    assert(WildTerrain_IsTreeMaterial("tree01"));
    assert(!WildTerrain_IsTreeMaterial("wcliff") && !WildTerrain_IsTreeMaterial("tshadow"));
    BerryPatch plant = { .berryID = 6, .yield = 3 };
    for (int stage = BERRY_GROWTH_STAGE_NONE; stage < BERRY_GROWTH_STAGE_FRUIT; stage++) {
        plant.growthStage = stage;
        assert(!WildForaging_IsRipe(&plant));
    }
    plant.growthStage = BERRY_GROWTH_STAGE_FRUIT;
    assert(WildForaging_IsRipe(&plant) && plant.yield == 3);
    plant.yield = 0;
    assert(!WildForaging_IsRipe(&plant));
    assert(WildForaging_Shake(-1) == 0 && WildForaging_Shake(WILD_FORAGE_IMPACT) == 0);
    assert(WildForaging_Shake(WILD_FORAGE_IMPACT + 2) > 0 && WildForaging_Shake(WILD_FORAGE_IMPACT + 8) < 0);
    assert(WildForaging_Shake(WILD_FORAGE_EAT) == 0);
}

static void TestShelter(void)
{
    WildPath spot;
    const char *patch[] = { "##T##", ".#...", "...#T" };
    assert(WildTerrain_Find(0, 1, Probe, patch, &spot));
    assert(spot.x == 2 && spot.z == 1 && spot.facing == DIR_NORTH && spot.length == 4);
    assert(spot.directions[0] == DIR_SOUTH && spot.directions[1] == DIR_EAST && spot.directions[2] == DIR_EAST && spot.directions[3] == DIR_NORTH);
    assert(WildTerrain_Find(2, 1, Probe, patch, &spot) && spot.length == 0);
    assert(!WildTerrain_Find(1, 1, Probe, patch, &spot));
    patch[2] = ".#.#T";
    assert(!WildTerrain_Find(0, 1, Probe, patch, &spot));
    const char *strip[] = { "", "........T", "" };
    assert(WildTerrain_Find(1, 1, Probe, strip, &spot) && spot.length == WILD_PATH_STEPS);
    assert(spot.x == 7 && spot.z == 1 && spot.facing == DIR_EAST);
    assert(!WildTerrain_Find(0, 1, Probe, strip, &spot));

    // An occupied centre, a lamp beyond walking range and a wall across the approach.
    assert(WildTerrain_Approach(1, 1, 8, 1, Probe, strip, &spot));
    assert(spot.x == 7 && spot.z == 1 && spot.facing == DIR_EAST && spot.length == 6);
    assert(WildTerrain_Approach(0, 1, 10, 1, Probe, strip, &spot) && spot.x == 6 && spot.length == 6);
    assert(WildTerrain_Approach(6, 1, 7, 1, Probe, strip, &spot) && spot.length == 0 && spot.facing == DIR_EAST);
    assert(WildTerrain_Approach(0, 1, 2, 1, Probe, patch, &spot) && spot.length == 0);
    assert(!WildTerrain_Approach(1, 1, 2, 1, Probe, patch, &spot));
}

static void TestHerds(void)
{
    // The same place and time always give the same herd; blocks begin when the tables change (4, 10 and 20).
    assert(WildHerd_TimeBlock(5, 4) != WildHerd_TimeBlock(5, 3) && WildHerd_TimeBlock(5, 10) != WildHerd_TimeBlock(5, 9));
    assert(WildHerd_TimeBlock(5, 20) != WildHerd_TimeBlock(5, 19) && WildHerd_TimeBlock(5, 23) != WildHerd_TimeBlock(6, 0));
    int herds = 0, drinkers = 0, sizes[WILD_HERD_MAX + 1] = { 0 }, evolved = 0, chosen = 0;
    static const u16 species[] = { SPECIES_BIDOOF, SPECIES_BIBAREL, SPECIES_ONIX, SPECIES_STARAPTOR, SPECIES_STARLY };
    static const u8 odds[] = { 40, 20, 19, 1, 20 };
    for (int cell = 0; cell < 4000; cell++) {
        u32 key = WildHerd_Key(1234, 0, cell % 60, cell / 60, 9);
        assert(key == WildHerd_Key(1234, 0, cell % 60, cell / 60, 9));
        if (key == 0) {
            continue;
        }
        herds++;
        drinkers += WildHerd_Drinks(key) != FALSE;
        int size = WildHerd_Size(key, 15);
        assert(size >= WILD_HERD_MIN && size <= WILD_HERD_MAX && WildHerd_Size(key, 4) <= 4 && WildHerd_Size(key, 2) == 0);
        sizes[size]++;
        assert(WildHerd_SleepRoll(key) >= 0 && WildHerd_SleepRoll(key) < 100);
        for (int i = 0; i < WILD_HERD_HOME_TRIES; i++) {
            int x, z;
            WildHerd_HomeTile(key, 3, 7, i, &x, &z);
            assert(x / WILD_HERD_CELL_TILES == 3 && z / WILD_HERD_CELL_TILES == 7);
        }
        u16 leader = 0, member = 0;
        if (WildHerd_ChooseSpecies(key, species, odds, 5, &leader, &member)) {
            chosen++;
            assert(leader != SPECIES_ONIX && WildBehavior_Get(leader).line == WildBehavior_Get(member).line);
            assert(member == SPECIES_BIDOOF || member == SPECIES_STARLY);
            evolved += leader == SPECIES_BIBAREL;
        }
        assert(!WildHerd_ChooseSpecies(key, &species[2], (const u8[]) { 100 }, 1, &leader, &member));
    }
    assert(herds > 1800 && herds < 2200 && drinkers > herds * 2 / 5 && drinkers < herds * 3 / 5);
    assert(sizes[3] > herds / 4 && sizes[4] > herds / 4 && sizes[5] > herds / 4);
    assert(chosen > herds * 9 / 10 && evolved > chosen / 3);
}

static void TestTrail(u32 key, const WildTrackMap *map, int *trails, int *longest)
{
    WildTrail trail = { .cellX = 3, .cellZ = 5 }, again = { .cellX = 3, .cellZ = 5 };
    if (!WildTracks_Lay(key, map, &trail)) {
        return;
    }
    WildTracks_Lay(key, map, &again);
    assert(memcmp(&trail, &again, sizeof(trail)) == 0);
    (*trails)++;
    *longest = trail.count > *longest ? trail.count : *longest;
    int endX = trail.endX - 3 * WILD_TRACK_CELL_TILES, endZ = trail.endZ - 5 * WILD_TRACK_CELL_TILES;
    assert(endX >= 0 && endX < 32 && endZ >= 0 && endZ < 32 && map->ground[endZ][endX] != WILD_TRACK_NO_GROUND);
    assert(trail.count >= 6 && trail.count <= WILD_TRACK_PRINTS);
    for (int i = 0; i < trail.count; i++) {
        const WildTrackPrint *print = &trail.prints[i];
        int x = (int)floorf(print->x / 16) - 3 * 32, z = (int)floorf(print->z / 16) - 5 * 32;
        assert(x >= 0 && x < 32 && z >= 0 && z < 32 && map->ground[z][x] == print->ground && print->ground != WILD_TRACK_NO_GROUND);
        assert(print->y == map->height[z][x]);
        assert(fabsf(hypotf(print->headingX, print->headingZ) - 1) < 0.01f);
    }
    // It leads to the Pokemon, which doesn't stand on its own prints.
    const WildTrackPrint *last = &trail.prints[trail.count - 1];
    float distance = hypotf(last->x - trail.endX * 16 - 8, last->z - trail.endZ * 16 - 8);
    assert(distance >= 12 && distance < 48);
}

static void TestTracks(void)
{
    static const u16 maps[] = {
        MAP_HEADER_ROUTE_212_SOUTH, MAP_HEADER_ROUTE_213, MAP_HEADER_ROUTE_216, MAP_HEADER_ROUTE_217,
        MAP_HEADER_ACUITY_LAKEFRONT, MAP_HEADER_ROUTE_222, MAP_HEADER_ROUTE_224, MAP_HEADER_ROUTE_228
    };
    int keys = 0, trails = 0, corridors = 0, longest = 0;
    static WildTrackMap open, corridor, small, cliff;
    memset(open.ground, WILD_TRACK_SNOW, sizeof(open.ground));
    for (int i = 0; i < 32; i++) {
        corridor.ground[16][i] = WILD_TRACK_SAND;
        small.ground[4][i % 8] = WILD_TRACK_MUD;
        // A ledge that nothing walks across, every ten tiles.
        for (int x = 0; x < 32; x++) {
            cliff.ground[i][x] = WILD_TRACK_SAND;
            cliff.height[i][x] = i / 10 * 16;
        }
    }
    // Check the whole of Route 213, including Snorlax's beach, on each visit.
    int visits[3] = { 0 };
    for (int block = 1; block <= 3000; block++) {
        u32 key = 0;
        for (int z = 25; z <= 26; z++) {
            for (int x = 20; x <= 22; x++) {
                u32 candidate = WildTracks_Key(1234, MAP_HEADER_ROUTE_213, x, z, block);
                assert(candidate == WildTracks_Key(1234, MAP_HEADER_ROUTE_213, x, z, block));
                if (candidate != 0) {
                    assert(key == 0);
                    assert(z == (x == 22 ? 25 : 26));
                    visits[x - 20]++;
                    key = candidate;
                }
            }
        }
        if (key == 0) {
            continue;
        }
        keys++;
        TestTrail(key, &open, &trails, &longest);
        TestTrail(key, &corridor, &corridors, &longest);
        WildTrail trail = { 0 };
        assert(!WildTracks_Lay(key, &small, &trail) && trail.count == 0);
        if (WildTracks_Lay(key, &cliff, &trail)) {
            for (int i = 0; i < trail.count; i++) {
                assert(trail.prints[i].y == cliff.height[trail.endZ][trail.endX]);
            }
        }
    }
    assert(visits[0] && visits[1] && visits[2]);
    assert(keys > 500 && keys < 700 && trails == keys && corridors > keys * 9 / 10 && longest <= WILD_TRACK_PRINTS);
    for (int i = 0; i < NELEMS(maps); i++) {
        assert(WildTracks_Species(77, maps[i], 0) != SPECIES_NONE && WildTracks_Species(77, maps[i], 6) == SPECIES_NONE);
        for (int key = 1; key < 40; key++) {
            for (int attempt = 0; attempt < 6; attempt++) {
                u16 species = WildTracks_Species(key, maps[i], attempt);
                assert(species == SPECIES_NONE || sFootprintTypes[species].hasPrint);
            }
        }
    }
    assert(WildTracks_Species(77, MAP_HEADER_ROUTE_201, 0) == SPECIES_NONE);
    assert(!WildTracks_IsFound(77));
    WildTracks_SetFound(77);
    assert(WildTracks_IsFound(77));
}

static u16 Same(u32 seed, u16 species, u8 level)
{
    return species;
}

static BOOL Visits(WildVisitorQuery query, u16 species)
{
    for (query.day = 0; query.day < 200; query.day++) {
        WildVisitors visitors;
        WildVisitors_List(&query, &visitors);
        for (int i = 0; i < visitors.count; i++) {
            if (visitors.species[i] == species) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static void TestVisitors(void)
{
    assert(WildVisitors_Season(12) == WILD_SEASON_WINTER && WildVisitors_Season(2) == WILD_SEASON_WINTER);
    assert(WildVisitors_Season(3) == WILD_SEASON_SPRING && WildVisitors_Season(8) == WILD_SEASON_SUMMER && WildVisitors_Season(11) == WILD_SEASON_AUTUMN);

    static const u16 residents[] = { SPECIES_BIDOOF, SPECIES_NONE, SPECIES_JUMPLUFF };
    WildVisitorQuery query = { .seed = 9, .map = MAP_HEADER_ROUTE_209, .month = 4, .hour = 12, .level = 18, .residents = residents, .residentCount = 3, .fit = Same };
    assert(Visits(query, SPECIES_MAREEP) && !Visits(query, SPECIES_HOPPIP)); // Jumpluff's line lives there
    assert(Visits(query, SPECIES_LEDYBA) && !Visits(query, SPECIES_SWINUB));
    query.hour = 22;
    assert(!Visits(query, SPECIES_LEDYBA));
    query.month = 7;
    assert(Visits(query, SPECIES_VOLBEAT) && Visits(query, SPECIES_TAUROS));
    query.level = 5;
    assert(!Visits(query, SPECIES_TAUROS));
    query.month = 1;
    assert(Visits(query, SPECIES_SWINUB) && !Visits(query, SPECIES_ELECTRIKE) && !Visits(query, SPECIES_CASTFORM));
    query.weather = OVERWORLD_WEATHER_THUNDERSTORM;
    assert(Visits(query, SPECIES_ELECTRIKE));
    query.water = TRUE;
    assert(Visits(query, SPECIES_SEEL) && !Visits(query, SPECIES_ELECTRIKE));

    int changes = 0;
    u16 last = SPECIES_NONE;
    for (query.map = 0; query.map < MAP_HEADER_COUNT; query.map++) {
        for (int month = 1; month <= 12; month++) {
            for (int day = 0; day < 20; day++) {
                query.month = month;
                query.day = day;
                query.water = day & 1;
                query.weather = day % 17;
                WildVisitors visitors, again;
                WildVisitors_List(&query, &visitors);
                WildVisitors_List(&query, &again);
                assert(memcmp(&visitors, &again, sizeof(visitors)) == 0 && visitors.count <= WILD_VISITOR_MAX);
                for (int i = 0; i < visitors.count; i++) {
                    assert(visitors.species[i] != SPECIES_NONE && visitors.odds[i] != 0);
                    for (int j = 0; j < i; j++) {
                        assert(WildBehavior_Get(visitors.species[i]).line != WildBehavior_Get(visitors.species[j]).line);
                    }
                }
                if (visitors.count != 0) {
                    changes += visitors.species[0] != last;
                    last = visitors.species[0];
                }
            }
        }
    }
    assert(changes > 1000);
    query.map = MAP_HEADER_OLD_CHATEAU;
    WildVisitors none;
    WildVisitors_List(&query, &none);
    assert(none.count == 0);
}

int main(void)
{
    TestActivities();
    TestQuirks();
    TestWeather();
    TestShelter();
    TestForaging();
    TestEnvironmentalPlay();
    TestReactions();
    TestTerritories();
    TestFamilies();
    TestNesting();
    TestVisitors();
    TestTracks();
    assert(Sleepers(SPECIES_BIDOOF, TIMEOFDAY_NIGHT, FALSE) == 75 && Sleepers(SPECIES_BIDOOF, TIMEOFDAY_LATE_NIGHT, FALSE) == 75);
    assert(Sleepers(SPECIES_BIDOOF, TIMEOFDAY_MORNING, FALSE) == 0 && Sleepers(SPECIES_BIDOOF, TIMEOFDAY_TWILIGHT, FALSE) == 0);
    assert(Sleepers(SPECIES_HOOTHOOT, TIMEOFDAY_DAY, FALSE) == 75 && Sleepers(SPECIES_HOOTHOOT, TIMEOFDAY_TWILIGHT, FALSE) == 0);
    assert(Sleepers(SPECIES_ZUBAT, TIMEOFDAY_DAY, TRUE) == 0 && Sleepers(SPECIES_MACHOP, TIMEOFDAY_NIGHT, TRUE) == 0);
    assert(Sleepers(SPECIES_GEODUDE, TIMEOFDAY_NIGHT, FALSE) == 0 && Sleepers(SPECIES_MAGIKARP, TIMEOFDAY_NIGHT, FALSE) == 0);
    assert(Sleepers(SPECIES_SNORLAX, TIMEOFDAY_DAY, FALSE) == 80 && Sleepers(SPECIES_ABRA, TIMEOFDAY_NIGHT, TRUE) == 80);

    assert(WildBehavior_Get(SPECIES_STARLY).temper == WILD_TEMPER_TIMID);
    assert(WildBehavior_Get(SPECIES_LUXIO).temper == WILD_TEMPER_AGGRESSIVE);
    assert(WildBehavior_Get(SPECIES_BIDOOF).temper == WILD_TEMPER_CALM);
    // The last species is in the table; anything outside it is harmless.
    assert(WildBehavior_Get(SPECIES_ARCEUS).hours == WILD_HOURS_DAY);
    assert(WildBehavior_Get(SPECIES_NONE).temper == WILD_TEMPER_CALM && WildBehavior_Get(SPECIES_EGG).hours == WILD_HOURS_ALWAYS);
    assert(WildBehavior_Get(-1).temper == WILD_TEMPER_CALM && WildBehavior_Get(30000).temper == WILD_TEMPER_CALM);

    for (int front = 0; front < 2; front++) {
        assert(WildBehavior_NoticeRange(WILD_TEMPER_CALM, TRUE, TRUE, front) == 0);
        assert(WildBehavior_NoticeRange(WILD_TEMPER_TIMID, FALSE, FALSE, front) == 0);
        assert(WildBehavior_NoticeRange(WILD_TEMPER_TIMID, TRUE, TRUE, front) > WildBehavior_NoticeRange(WILD_TEMPER_TIMID, TRUE, FALSE, front));
        assert(WildBehavior_NoticeRange(WILD_TEMPER_AGGRESSIVE, FALSE, FALSE, front) > 0);
    }
    assert(WildBehavior_IsPeacefulMap(MAP_HEADER_ROUTE_201) && WildBehavior_IsPeacefulMap(MAP_HEADER_ROUTE_202));
    assert(!WildBehavior_IsPeacefulMap(MAP_HEADER_ROUTE_203));
    assert(WildBehavior_Get(SPECIES_BIBAREL).line == SPECIES_BIDOOF && WildBehavior_Get(SPECIES_STARAPTOR).stage == 2);
    TestHerds();
    puts("Wild behaviour tests passed for species quirks, activities, environmental play, nests, families, territories, chain reactions, foraging, weather, shelter, hours, tempers, notice ranges, peaceful routes and herds.");
}
