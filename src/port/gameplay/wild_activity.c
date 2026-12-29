#include "port/gameplay/wild_activity.h"

#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_reactions.h"

enum WildActivityKind WildActivity_Habit(int species, BOOL water)
{
    if (water) {
        switch (species) {
        case SPECIES_MAGIKARP:
        case SPECIES_GOLDEEN:
        case SPECIES_REMORAID:
        case SPECIES_FINNEON:
        case SPECIES_MANTYKE:
        case SPECIES_BUIZEL:
        case SPECIES_FLOATZEL:
        case SPECIES_MARILL:
        case SPECIES_WOOPER:
            return WILD_ACTIVITY_SPLASH;
        case SPECIES_PSYDUCK:
            return WILD_ACTIVITY_HEADACHE;
        default:
            return WILD_ACTIVITY_NONE;
        }
    }

    switch (species) {
    case SPECIES_BIDOOF:
    case SPECIES_BIBAREL:
    case SPECIES_PONYTA:
    case SPECIES_RAPIDASH:
    case SPECIES_GIRAFARIG:
    case SPECIES_STANTLER:
    case SPECIES_MAREEP:
    case SPECIES_TAUROS:
    case SPECIES_MILTANK:
        return WILD_ACTIVITY_GRAZE;
    case SPECIES_STARLY:
    case SPECIES_STARAVIA:
    case SPECIES_PIDGEY:
    case SPECIES_SPEAROW:
    case SPECIES_TAILLOW:
    case SPECIES_WINGULL:
    case SPECIES_MURKROW:
    case SPECIES_CHATOT:
        return WILD_ACTIVITY_PECK;
    case SPECIES_SWINUB:
    case SPECIES_PILOSWINE:
    case SPECIES_DIGLETT:
    case SPECIES_DUGTRIO:
    case SPECIES_SANDSHREW:
    case SPECIES_SANDSLASH:
    case SPECIES_HIPPOPOTAS:
        return WILD_ACTIVITY_DIG;
    case SPECIES_BUNEARY:
    case SPECIES_LOPUNNY:
    case SPECIES_SPOINK:
    case SPECIES_AZURILL:
    case SPECIES_MARILL:
    case SPECIES_HOPPIP:
    case SPECIES_SKIPLOOM:
        return WILD_ACTIVITY_HOP;
    case SPECIES_PACHIRISU:
    case SPECIES_ZIGZAGOON:
    case SPECIES_BUIZEL:
    case SPECIES_FLOATZEL:
    case SPECIES_AIPOM:
    case SPECIES_PICHU:
    case SPECIES_PIKACHU:
    case SPECIES_SHINX:
        return WILD_ACTIVITY_DART;
    case SPECIES_MACHOP:
    case SPECIES_MACHOKE:
    case SPECIES_RIOLU:
    case SPECIES_MEDITITE:
    case SPECIES_MEDICHAM:
        return WILD_ACTIVITY_TRAIN;
    case SPECIES_PSYDUCK:
        return WILD_ACTIVITY_HEADACHE;
    case SPECIES_NOSEPASS:
    case SPECIES_PROBOPASS:
        return WILD_ACTIVITY_NORTH;
    case SPECIES_CLEFFA:
    case SPECIES_CLEFAIRY:
    case SPECIES_RALTS:
    case SPECIES_KIRLIA:
    case SPECIES_ROSELIA:
    case SPECIES_BUDEW:
    case SPECIES_MIME_JR:
        return WILD_ACTIVITY_DANCE;
    default:
        return WILD_ACTIVITY_NONE;
    }
}

BOOL WildActivity_Hunts(int hunter, int prey)
{
    switch (hunter) {
    case SPECIES_LUXIO:
    case SPECIES_LUXRAY:
    case SPECIES_STARAPTOR:
    case SPECIES_PURUGLY:
    case SPECIES_HOUNDOUR:
    case SPECIES_HOUNDOOM:
        return prey == SPECIES_BIDOOF || prey == SPECIES_STARLY || prey == SPECIES_BUNEARY || prey == SPECIES_RATTATA;
    case SPECIES_SNEASEL:
    case SPECIES_WEAVILE:
        return prey == SPECIES_SWINUB || prey == SPECIES_SNORUNT;
    case SPECIES_STARLY:
    case SPECIES_STARAVIA:
        return prey == SPECIES_WURMPLE || prey == SPECIES_KRICKETOT;
    case SPECIES_FLOATZEL:
    case SPECIES_GYARADOS:
    case SPECIES_SHARPEDO:
        return prey == SPECIES_MAGIKARP || prey == SPECIES_FINNEON || prey == SPECIES_REMORAID;
    default:
        return FALSE;
    }
}

enum WildActivityKind WildActivity_Meeting(int a, int b, enum TimeOfDay time, BOOL *swap)
{
    WildBehavior left = WildBehavior_Get(a), right = WildBehavior_Get(b);
    *swap = FALSE;
    if (a == SPECIES_CHATOT || b == SPECIES_CHATOT) {
        *swap = a == SPECIES_CHATOT;
        return a == b ? WILD_ACTIVITY_DUET : WILD_ACTIVITY_MIMIC;
    }
    if (WildActivity_Hunts(a, b)) {
        return WILD_ACTIVITY_HUNT;
    }
    if (WildActivity_Hunts(b, a)) {
        *swap = TRUE;
        return WILD_ACTIVITY_HUNT;
    }
    if (left.line == right.line) {
        switch (left.line) {
        case SPECIES_KRICKETOT:
        case SPECIES_HOOTHOOT:
            if (time == TIMEOFDAY_TWILIGHT || time == TIMEOFDAY_NIGHT || time == TIMEOFDAY_LATE_NIGHT) {
                return WILD_ACTIVITY_DUET;
            }
            break;
        case SPECIES_MACHOP:
        case SPECIES_MEDITITE:
        case SPECIES_RIOLU:
        case SPECIES_GEODUDE:
            return WILD_ACTIVITY_SPAR;
        case SPECIES_SHINX:
        case SPECIES_BUNEARY:
        case SPECIES_PICHU:
        case SPECIES_PACHIRISU:
        case SPECIES_BUIZEL:
        case SPECIES_AZURILL:
        case SPECIES_AIPOM:
        case SPECIES_PONYTA:
            if (left.stage == 0 && right.stage == 0) {
                return WILD_ACTIVITY_TAG;
            }
            break;
        }
    }
    if (left.temper == WILD_TEMPER_AGGRESSIVE || right.temper == WILD_TEMPER_AGGRESSIVE) {
        return WILD_ACTIVITY_SPAR;
    }
    return WILD_ACTIVITY_GREET;
}

// Each row ends with a zero duration. A blocked step never holds up the next gesture.
static const WildActivityStep sActivities[WILD_ACTIVITY_COUNT][12] = {
    [WILD_ACTIVITY_GRAZE] = {
        { 32, WILD_GESTURE_BOW },
        { 10, WILD_GESTURE_RUSTLE },
        { 34, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_PECK] = {
        { 8, WILD_GESTURE_RUSTLE },
        { 31, WILD_GESTURE_BOW },
        { 15, WILD_GESTURE_TURN },
    },
    [WILD_ACTIVITY_DIG] = {
        { 12, WILD_GESTURE_BOW },
        { 15, WILD_GESTURE_DIG },
        { 12, WILD_GESTURE_BOW },
        { 22, WILD_GESTURE_DIG },
    },
    [WILD_ACTIVITY_HOP] = {
        { 18, WILD_GESTURE_HOP },
        { 16, WILD_GESTURE_HOP },
        { 15, WILD_GESTURE_TURN },
    },
    [WILD_ACTIVITY_DART] = {
        { 1, WILD_GESTURE_DASH },
        { 8, WILD_GESTURE_DASH },
        { 6, WILD_GESTURE_REVERSE },
        { 1, WILD_GESTURE_DASH },
        { 10, WILD_GESTURE_DASH },
    },
    [WILD_ACTIVITY_TRAIN] = {
        { 30, WILD_GESTURE_BOW },
        { 14, WILD_GESTURE_HOP },
        { 8, WILD_GESTURE_REVERSE },
        { 14, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_HEADACHE] = {
        { 12, WILD_GESTURE_TURN },
        { 16, WILD_GESTURE_REVERSE },
        { 45, WILD_GESTURE_PUZZLED },
    },
    [WILD_ACTIVITY_NORTH] = {
        { 100, WILD_GESTURE_NORTH },
    },
    [WILD_ACTIVITY_DANCE] = {
        { 6, WILD_GESTURE_TURN },
        { 6, WILD_GESTURE_TURN },
        { 6, WILD_GESTURE_TURN },
        { 6, WILD_GESTURE_TURN },
        { 18, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_SPLASH] = {
        { 12, WILD_GESTURE_HOP },
        { 18, WILD_GESTURE_RIPPLE, .firstEvent = WILD_EVENT_SPLASH },
        { 12, WILD_GESTURE_HOP },
        { 15, WILD_GESTURE_RIPPLE },
    },
    [WILD_ACTIVITY_FOLLOWER_GREET] = {
        { 15, WILD_GESTURE_FACE },
        { 32, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_FOLLOWER_PLAY] = {
        { 12, WILD_GESTURE_FACE },
        { 14, WILD_GESTURE_HOP },
        { 14, WILD_GESTURE_TURN },
        { 14, WILD_GESTURE_FACE },
        { 14, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_TRAIL_KIN] = {
        { 6, WILD_GESTURE_FACE },
        { 4, WILD_GESTURE_APPROACH },
        { 10, WILD_GESTURE_HOP },
        { 4, WILD_GESTURE_APPROACH },
        { 22, WILD_GESTURE_FACE },
    },
    [WILD_ACTIVITY_GREET] = {
        { 12, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 8, WILD_GESTURE_APPROACH },
        { 8, WILD_GESTURE_FACE, WILD_GESTURE_APPROACH },
        { 15, WILD_GESTURE_BOW, WILD_GESTURE_FACE },
        { 34, WILD_GESTURE_WAIT, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_TAG] = {
        { 14, WILD_GESTURE_HOP, WILD_GESTURE_FACE, .firstEvent = WILD_EVENT_PLAY },
        { 3, WILD_GESTURE_RETREAT },
        { 3, WILD_GESTURE_RETREAT, WILD_GESTURE_PURSUE },
        { 3, WILD_GESTURE_FACE, WILD_GESTURE_PURSUE },
        { 14, WILD_GESTURE_FACE, WILD_GESTURE_HOP },
        { 3, WILD_GESTURE_WAIT, WILD_GESTURE_RETREAT },
        { 3, WILD_GESTURE_PURSUE, WILD_GESTURE_RETREAT },
        { 3, WILD_GESTURE_PURSUE, WILD_GESTURE_FACE },
        { 15, WILD_GESTURE_HOP, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_SPAR] = {
        { 14, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 16, WILD_GESTURE_HOP },
        { 16, WILD_GESTURE_WAIT, WILD_GESTURE_HOP },
        { 8, WILD_GESTURE_PURSUE },
        { 12, WILD_GESTURE_HOP, WILD_GESTURE_FACE },
        { 12, WILD_GESTURE_WAIT, WILD_GESTURE_RETREAT },
        { 20, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
    },
    [WILD_ACTIVITY_HUNT] = {
        { 22, WILD_GESTURE_FACE },
        { 15, WILD_GESTURE_APPROACH },
        { 10, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 2, WILD_GESTURE_WAIT, WILD_GESTURE_RETREAT, .secondEvent = WILD_EVENT_ALARM },
        { 2, WILD_GESTURE_PURSUE, WILD_GESTURE_RETREAT },
        { 6, WILD_GESTURE_PURSUE },
        { 20, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
    },
    [WILD_ACTIVITY_DUET] = {
        { 14, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 48, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
        { 40, WILD_GESTURE_WAIT, WILD_GESTURE_CALL },
    },
    [WILD_ACTIVITY_MIMIC] = {
        { 14, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 48, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
        { 24, WILD_GESTURE_WAIT, WILD_GESTURE_COPY },
        { 36, WILD_GESTURE_PUZZLED },
    },
    [WILD_ACTIVITY_RAIN_PLAY] = {
        { 14, WILD_GESTURE_HOP },
        { 3, WILD_GESTURE_DASH },
        { 14, WILD_GESTURE_HOP },
        { 8, WILD_GESTURE_TURN },
        { 8, WILD_GESTURE_DASH },
    },
    [WILD_ACTIVITY_RAIN_SWIM] = {
        { 12, WILD_GESTURE_HOP },
        { 12, WILD_GESTURE_RIPPLE, .firstEvent = WILD_EVENT_SPLASH },
        { 1, WILD_GESTURE_DASH },
        { 20, WILD_GESTURE_RIPPLE },
    },
    [WILD_ACTIVITY_SOAK] = {
        { 42, WILD_GESTURE_NORTH },
        { 30, WILD_GESTURE_BOW },
        { 18, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_CHARGE] = {
        { 16, WILD_GESTURE_NORTH },
        { 13, WILD_GESTURE_HOP },
        { 13, WILD_GESTURE_HOP },
        { 1, WILD_GESTURE_DASH },
        { 5, WILD_GESTURE_REVERSE },
        { 8, WILD_GESTURE_DASH },
    },
    [WILD_ACTIVITY_FLURRY] = {
        { 5, WILD_GESTURE_TURN },
        { 14, WILD_GESTURE_HOP },
        { 5, WILD_GESTURE_TURN },
        { 14, WILD_GESTURE_HOP },
        { 8, WILD_GESTURE_DASH },
    },
    [WILD_ACTIVITY_LISTEN] = {
        { 28, WILD_GESTURE_TURN },
        { 32, WILD_GESTURE_REVERSE },
        { 15, WILD_GESTURE_TURN },
    },
    [WILD_ACTIVITY_BRACE] = {
        { 30, WILD_GESTURE_BOW },
        { 24, WILD_GESTURE_WAIT },
        { 30, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_WATCH] = {
        { 8, WILD_GESTURE_FACE },
        { 32, WILD_GESTURE_PUZZLED },
    },
    [WILD_ACTIVITY_INVESTIGATE] = {
        { 7, WILD_GESTURE_FACE },
        { 2, WILD_GESTURE_APPROACH },
        { 5, WILD_GESTURE_APPROACH },
        { 6, WILD_GESTURE_RUSTLE, .firstEvent = WILD_EVENT_RUSTLE },
        { 32, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_STARTLE] = {
        { 4, WILD_GESTURE_FACE },
        { 12, WILD_GESTURE_HOP, .firstEvent = WILD_EVENT_ALARM },
        { 2, WILD_GESTURE_RETREAT },
        { 22, WILD_GESTURE_FACE },
    },
    [WILD_ACTIVITY_ANSWER] = {
        { 24, WILD_GESTURE_FACE },
        { 30, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
    },
    [WILD_ACTIVITY_JOIN] = {
        { 6, WILD_GESTURE_FACE },
        { 17, WILD_GESTURE_HOP, .firstEvent = WILD_EVENT_PLAY },
        { 16, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_SPLASH_BACK] = {
        { 5, WILD_GESTURE_FACE },
        { 12, WILD_GESTURE_HOP },
        { 24, WILD_GESTURE_RIPPLE, .firstEvent = WILD_EVENT_SPLASH },
    },
    [WILD_ACTIVITY_FLINCH] = {
        { 30, WILD_GESTURE_BOW },
        { 8, WILD_GESTURE_WAIT },
    },
    [WILD_ACTIVITY_CHALLENGE] = {
        { 8, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 16, WILD_GESTURE_WARN, WILD_GESTURE_WAIT, .firstEvent = WILD_EVENT_ALARM },
        { 8, WILD_GESTURE_APPROACH, WILD_GESTURE_YIELD },
        { 6, WILD_GESTURE_FACE, WILD_GESTURE_YIELD },
        { 20, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
    },
    [WILD_ACTIVITY_STANDOFF] = {
        { 8, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 18, WILD_GESTURE_WARN, WILD_GESTURE_WAIT, .firstEvent = WILD_EVENT_ALARM },
        { 18, WILD_GESTURE_WAIT, WILD_GESTURE_WARN },
        { 20, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 12, WILD_GESTURE_REVERSE, WILD_GESTURE_REVERSE },
    },
    [WILD_ACTIVITY_TEND] = {
        { 8, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 12, WILD_GESTURE_CALL, WILD_GESTURE_FACE, .firstEvent = WILD_EVENT_CALL },
        { 5, WILD_GESTURE_FACE, WILD_GESTURE_APPROACH },
        { 5, WILD_GESTURE_APPROACH, WILD_GESTURE_FACE },
        { 5, WILD_GESTURE_FACE, WILD_GESTURE_APPROACH },
        { 18, WILD_GESTURE_BOW, WILD_GESTURE_FACE },
        { 16, WILD_GESTURE_FACE, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_PROTECT] = {
        { 5, WILD_GESTURE_FACE, WILD_GESTURE_COVER },
        { 5, WILD_GESTURE_COVER, WILD_GESTURE_FACE },
        { 5, WILD_GESTURE_COVER, WILD_GESTURE_FACE },
        { 24, WILD_GESTURE_WARN, WILD_GESTURE_FACE, .firstEvent = WILD_EVENT_ALARM },
        { 12, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 14, WILD_GESTURE_BOW, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_FEED] = {
        { 8, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 12, WILD_GESTURE_CALL, WILD_GESTURE_APPROACH, .firstEvent = WILD_EVENT_CALL },
        { 6, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { WILD_FEED_OFFER_TICKS, WILD_GESTURE_BOW, WILD_GESTURE_BOW },
        { 18, WILD_GESTURE_FACE, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_TREE_RUN] = {
        { 12, WILD_GESTURE_HOP, .firstEvent = WILD_EVENT_RUSTLE },
        { 6, WILD_GESTURE_REVERSE },
    },
    [WILD_ACTIVITY_ROCK_DRILL] = {
        { 18, WILD_GESTURE_BOW },
        { 14, WILD_GESTURE_HOP },
        { 6, WILD_GESTURE_DIG },
        { 14, WILD_GESTURE_HOP },
        { 6, WILD_GESTURE_DIG },
        { 24, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_MAGNET] = {
        { 24, WILD_GESTURE_WAIT },
        { 42, WILD_GESTURE_HOP },
        { 24, WILD_GESTURE_WAIT },
    },
    [WILD_ACTIVITY_MOON_DANCE] = {
        { 16, WILD_GESTURE_NORTH },
        { 8, WILD_GESTURE_TURN },
        { 8, WILD_GESTURE_TURN },
        { 8, WILD_GESTURE_TURN },
        { 8, WILD_GESTURE_TURN },
        { 38, WILD_GESTURE_HOP, .firstEvent = WILD_EVENT_PLAY },
    },
    [WILD_ACTIVITY_PARCEL] = {
        { 16, WILD_GESTURE_REVERSE },
        { 75, WILD_GESTURE_HOP },
        { 22, WILD_GESTURE_PUZZLED },
    },
    [WILD_ACTIVITY_SNUFFLE] = {
        { 26, WILD_GESTURE_BOW },
        { 3, WILD_GESTURE_STEP },
        { 21, WILD_GESTURE_BOW },
        { 15, WILD_GESTURE_RUSTLE, .firstEvent = WILD_EVENT_RUSTLE },
        { 18, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_RACE] = {
        { 10, WILD_GESTURE_FACE, WILD_GESTURE_FACE },
        { 1, WILD_GESTURE_RACE },
        { 1, WILD_GESTURE_RACE },
        { 1, WILD_GESTURE_RACE },
        { 1, WILD_GESTURE_RACE },
        { 22, WILD_GESTURE_HOP, WILD_GESTURE_RIPPLE, .secondEvent = WILD_EVENT_SPLASH },
    },
    [WILD_ACTIVITY_SONAR] = {
        { 32, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
        { 24, WILD_GESTURE_REVERSE },
        { 10, WILD_GESTURE_DASH },
    },
    [WILD_ACTIVITY_DRIFT] = {
        { 104, WILD_GESTURE_WAIT },
    },
    [WILD_ACTIVITY_MIRROR] = {
        { 62, WILD_GESTURE_WAIT },
        { 20, WILD_GESTURE_REVERSE },
    },
    [WILD_ACTIVITY_CROAK] = {
        { 26, WILD_GESTURE_WAIT },
        { 36, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
    },
    [WILD_ACTIVITY_THUMP] = {
        { 30, WILD_GESTURE_TURN },
        { 14, WILD_GESTURE_HOP },
        { 6, WILD_GESTURE_RUSTLE, .firstEvent = WILD_EVENT_RUSTLE },
        { 14, WILD_GESTURE_HOP },
        { 14, WILD_GESTURE_RUSTLE },
    },
    [WILD_ACTIVITY_GNAW] = {
        { 13, WILD_GESTURE_RUSTLE },
        { 54, WILD_GESTURE_WAIT },
        { 12, WILD_GESTURE_TURN },
    },
    [WILD_ACTIVITY_CONDUCT] = {
        { 18, WILD_GESTURE_BOW },
        { 64, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
        { 28, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_CHIME] = {
        { 38, WILD_GESTURE_WAIT },
        { 38, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
    },
    [WILD_ACTIVITY_FIREFLY] = {
        { 72, WILD_GESTURE_WAIT },
        { 8, WILD_GESTURE_DASH },
    },
    [WILD_ACTIVITY_FIGURE_EIGHT] = {
        { 75, WILD_GESTURE_WAIT },
    },
    [WILD_ACTIVITY_FLOP] = {
        { 14, WILD_GESTURE_HOP },
        { 18, WILD_GESTURE_RIPPLE, .firstEvent = WILD_EVENT_SPLASH },
        { 14, WILD_GESTURE_HOP },
        { 22, WILD_GESTURE_RIPPLE },
    },
    [WILD_ACTIVITY_SWAY] = {
        { 60, WILD_GESTURE_WAIT },
        { 16, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_STUMBLE] = {
        { 24, WILD_GESTURE_STEP },
        { 6, WILD_GESTURE_LEFT },
        { 24, WILD_GESTURE_STEP },
        { 20, WILD_GESTURE_PUZZLED },
    },
    [WILD_ACTIVITY_MEDITATE] = {
        { 16, WILD_GESTURE_BOW },
        { 96, WILD_GESTURE_WAIT },
    },
    [WILD_ACTIVITY_ZIGZAG] = {
        { 1, WILD_GESTURE_DASH },
        { 1, WILD_GESTURE_TURN },
        { 1, WILD_GESTURE_DASH },
        { 1, WILD_GESTURE_LEFT },
        { 1, WILD_GESTURE_DASH },
        { 20, WILD_GESTURE_BOW },
    },
    [WILD_ACTIVITY_HOWL] = {
        { 20, WILD_GESTURE_NORTH },
        { 54, WILD_GESTURE_CALL, .firstEvent = WILD_EVENT_CALL },
        { 10, WILD_GESTURE_REVERSE },
    },
    [WILD_ACTIVITY_WITHDRAW] = {
        { 90, WILD_GESTURE_WAIT },
        { 14, WILD_GESTURE_HOP },
    },
    [WILD_ACTIVITY_STATIC] = {
        { 28, WILD_GESTURE_BOW },
        { 32, WILD_GESTURE_HOP },
        { 6, WILD_GESTURE_DASH },
    },
    [WILD_ACTIVITY_MIME] = {
        { 24, WILD_GESTURE_WAIT },
        { 5, WILD_GESTURE_TURN },
        { 24, WILD_GESTURE_WAIT },
        { 25, WILD_GESTURE_PUZZLED },
    },
    [WILD_ACTIVITY_CHOMP] = {
        { 22, WILD_GESTURE_BOW },
        { 6, WILD_GESTURE_DASH },
        { 16, WILD_GESTURE_DIG },
        { 20, WILD_GESTURE_REVERSE },
    },
};

BOOL WildActivity_AwaitingCall(const WildActivity *activity)
{
    if (activity->ticks != 1 || activity->step >= NELEMS(sActivities[0])
        || (activity->kind != WILD_ACTIVITY_MIMIC && activity->kind != WILD_ACTIVITY_DUET)) {
        return FALSE;
    }
    const WildActivityStep *next = &sActivities[activity->kind][activity->step];
    return next->first == WILD_GESTURE_CALL || next->second == WILD_GESTURE_CALL || next->second == WILD_GESTURE_COPY;
}

float WildActivity_Progress(const WildActivity *activity, int multiplier)
{
    if (!activity->step) {
        return 0;
    }
    const WildActivityStep *step = &sActivities[activity->kind][activity->step - 1];
    int duration = step->ticks * multiplier;
    return activity->ticks >= duration ? 0 : (float)(duration - activity->ticks) / duration;
}

const WildActivityStep *WildActivity_Advance(WildActivity *activity, int multiplier)
{
    if (activity->ticks != 0 && --activity->ticks != 0) {
        return NULL;
    }
    const WildActivityStep *steps = sActivities[activity->kind];
    if (activity->step >= NELEMS(sActivities[0]) || steps[activity->step].ticks == 0) {
        *activity = (WildActivity) { 0 };
        return NULL;
    }
    const WildActivityStep *step = &steps[activity->step++];
    activity->ticks = step->ticks * multiplier;
    return step;
}
