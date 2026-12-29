#include "port/gameplay/wild_reactions.h"

#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_foraging.h"

enum WildActivityKind WildReactions_Choose(enum WildEventKind event, int source, int listener, BOOL sameHerd, BOOL swimming, int distance)
{
    WildBehavior observer = WildBehavior_Get(listener);
    BOOL familiar = sameHerd || (source != SPECIES_NONE && observer.line == WildBehavior_Get(source).line);
    BOOL timid = observer.temper == WILD_TEMPER_TIMID;
    switch (event) {
    case WILD_EVENT_BERRY:
    case WILD_EVENT_TREE:
        if (distance <= 7 && !swimming && WildForaging_Interest(listener) != WILD_FORAGER_NONE) {
            return WILD_ACTIVITY_INVESTIGATE;
        }
        break;
    case WILD_EVENT_RUSTLE:
        return distance <= 4 ? WILD_ACTIVITY_WATCH : WILD_ACTIVITY_NONE;
    case WILD_EVENT_ALARM:
    case WILD_EVENT_BATTLE:
        if (distance <= 5 && observer.temper != WILD_TEMPER_AGGRESSIVE
            && (timid || familiar || event == WILD_EVENT_BATTLE || distance <= 2)) {
            return WILD_ACTIVITY_STARTLE;
        }
        break;
    case WILD_EVENT_CALL:
        if (distance <= 6 && (familiar || listener == SPECIES_CHATOT)) {
            return WILD_ACTIVITY_ANSWER;
        }
        break;
    case WILD_EVENT_PLAY:
        if (distance <= 4 && familiar && observer.stage == 0) {
            return WILD_ACTIVITY_JOIN;
        }
        break;
    case WILD_EVENT_SPLASH:
        if (distance <= 4 && swimming) {
            return WILD_ACTIVITY_SPLASH_BACK;
        }
        break;
    case WILD_EVENT_THUNDER:
        return distance <= 7 ? WILD_ACTIVITY_FLINCH : WILD_ACTIVITY_NONE;
    default:
        return WILD_ACTIVITY_NONE;
    }
    return distance <= 3 ? WILD_ACTIVITY_WATCH : WILD_ACTIVITY_NONE;
}
