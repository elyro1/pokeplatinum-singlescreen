#ifndef POKEPLATINUM_PORT_WILD_ACTIVITY_H
#define POKEPLATINUM_PORT_WILD_ACTIVITY_H

#include <nitro/types.h>

#include "constants/rtc.h"

// Short activities between normal steps. A pair shares one clock.
enum WildActivityKind {
    WILD_ACTIVITY_NONE,
    WILD_ACTIVITY_GRAZE,
    WILD_ACTIVITY_PECK,
    WILD_ACTIVITY_DIG,
    WILD_ACTIVITY_HOP,
    WILD_ACTIVITY_DART,
    WILD_ACTIVITY_TRAIN,
    WILD_ACTIVITY_HEADACHE,
    WILD_ACTIVITY_NORTH,
    WILD_ACTIVITY_DANCE,
    WILD_ACTIVITY_SPLASH,
    WILD_ACTIVITY_GREET,
    WILD_ACTIVITY_TAG,
    WILD_ACTIVITY_SPAR,
    WILD_ACTIVITY_HUNT,
    WILD_ACTIVITY_DUET,
    WILD_ACTIVITY_MIMIC,
    WILD_ACTIVITY_RAIN_PLAY,
    WILD_ACTIVITY_RAIN_SWIM,
    WILD_ACTIVITY_SOAK,
    WILD_ACTIVITY_CHARGE,
    WILD_ACTIVITY_FLURRY,
    WILD_ACTIVITY_LISTEN,
    WILD_ACTIVITY_BRACE,
    WILD_ACTIVITY_WATCH,
    WILD_ACTIVITY_INVESTIGATE,
    WILD_ACTIVITY_STARTLE,
    WILD_ACTIVITY_ANSWER,
    WILD_ACTIVITY_JOIN,
    WILD_ACTIVITY_SPLASH_BACK,
    WILD_ACTIVITY_FLINCH,
    WILD_ACTIVITY_CHALLENGE,
    WILD_ACTIVITY_STANDOFF,
    WILD_ACTIVITY_TEND,
    WILD_ACTIVITY_PROTECT,
    WILD_ACTIVITY_FEED,
    WILD_ACTIVITY_TREE_RUN,
    WILD_ACTIVITY_ROCK_DRILL,
    WILD_ACTIVITY_MAGNET,
    WILD_ACTIVITY_MOON_DANCE,
    WILD_ACTIVITY_PARCEL,
    WILD_ACTIVITY_SNUFFLE,
    WILD_ACTIVITY_RACE,
    WILD_ACTIVITY_SONAR,
    WILD_ACTIVITY_DRIFT,
    WILD_ACTIVITY_MIRROR,
    WILD_ACTIVITY_CROAK,
    WILD_ACTIVITY_THUMP,
    WILD_ACTIVITY_GNAW,
    WILD_ACTIVITY_CONDUCT,
    WILD_ACTIVITY_CHIME,
    WILD_ACTIVITY_FIREFLY,
    WILD_ACTIVITY_FIGURE_EIGHT,
    WILD_ACTIVITY_FLOP,
    WILD_ACTIVITY_SWAY,
    WILD_ACTIVITY_STUMBLE,
    WILD_ACTIVITY_MEDITATE,
    WILD_ACTIVITY_ZIGZAG,
    WILD_ACTIVITY_HOWL,
    WILD_ACTIVITY_WITHDRAW,
    WILD_ACTIVITY_STATIC,
    WILD_ACTIVITY_MIME,
    WILD_ACTIVITY_CHOMP,
    WILD_ACTIVITY_FOLLOWER_GREET,
    WILD_ACTIVITY_FOLLOWER_PLAY,
    WILD_ACTIVITY_TRAIL_KIN,
    WILD_ACTIVITY_COUNT
};

enum WildGesture {
    WILD_GESTURE_WAIT,
    WILD_GESTURE_FACE,
    WILD_GESTURE_NORTH,
    WILD_GESTURE_TURN,
    WILD_GESTURE_REVERSE,
    WILD_GESTURE_BOW,
    WILD_GESTURE_HOP,
    WILD_GESTURE_RUSTLE,
    WILD_GESTURE_DIG,
    WILD_GESTURE_RIPPLE,
    WILD_GESTURE_PUZZLED,
    WILD_GESTURE_CALL,
    WILD_GESTURE_COPY,
    WILD_GESTURE_DASH,
    WILD_GESTURE_APPROACH,
    WILD_GESTURE_PURSUE,
    WILD_GESTURE_RETREAT,
    WILD_GESTURE_WARN,
    WILD_GESTURE_YIELD,
    WILD_GESTURE_COVER,
    WILD_GESTURE_STEP,
    WILD_GESTURE_LEFT,
    WILD_GESTURE_RACE,
};

typedef struct WildActivity {
    u8 kind, step;
    u16 ticks;
} WildActivity;

typedef struct WildActivityStep {
    u8 ticks; // pause at 30 Hz after any movement finishes
    u8 first, second;
    u8 firstEvent, secondEvent; // enum WildEventKind, at the gesture that caused it
} WildActivityStep;

#define WILD_FEED_OFFER_TICKS 20

static inline BOOL WildActivity_IsResponse(int kind)
{
    return kind >= WILD_ACTIVITY_WATCH && kind <= WILD_ACTIVITY_FLINCH;
}

static inline BOOL WildActivity_IsChallenge(int kind)
{
    return kind == WILD_ACTIVITY_CHALLENGE || kind == WILD_ACTIVITY_STANDOFF;
}

enum WildActivityKind WildActivity_Habit(int species, BOOL water);
BOOL WildActivity_Hunts(int hunter, int prey);
// For asymmetric meetings, swap puts the hunter or the original caller first.
enum WildActivityKind WildActivity_Meeting(int a, int b, enum TimeOfDay time, BOOL *swap);
BOOL WildActivity_AwaitingCall(const WildActivity *activity);
float WildActivity_Progress(const WildActivity *activity, int multiplier);
// NULL during a pause. The kind goes back to NONE at the end.
const WildActivityStep *WildActivity_Advance(WildActivity *activity, int multiplier);

#endif
