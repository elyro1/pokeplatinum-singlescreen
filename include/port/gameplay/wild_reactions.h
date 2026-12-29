#ifndef POKEPLATINUM_PORT_WILD_REACTIONS_H
#define POKEPLATINUM_PORT_WILD_REACTIONS_H

#include "port/gameplay/wild_activity.h"

enum WildEventKind {
    WILD_EVENT_NONE,
    WILD_EVENT_BERRY,
    WILD_EVENT_TREE,
    WILD_EVENT_ALARM,
    WILD_EVENT_BATTLE,
    WILD_EVENT_CALL,
    WILD_EVENT_PLAY,
    WILD_EVENT_SPLASH,
    WILD_EVENT_THUNDER,
    WILD_EVENT_RUSTLE,
};

enum WildActivityKind WildReactions_Choose(enum WildEventKind event, int source, int listener, BOOL sameHerd, BOOL swimming, int distance);

#endif
