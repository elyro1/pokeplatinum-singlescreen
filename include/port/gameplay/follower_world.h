#ifndef POKEPLATINUM_PORT_FOLLOWER_WORLD_H
#define POKEPLATINUM_PORT_FOLLOWER_WORLD_H

#include "overworld_pokemon.h"

enum FollowerInterest {
    FOLLOWER_IDLE,
    FOLLOWER_GREET,
    FOLLOWER_PLAY,
    FOLLOWER_KIN,
    FOLLOWER_CAUTION,
    FOLLOWER_LISTEN,
    FOLLOWER_PARTNER,
    FOLLOWER_TRACKS,
    FOLLOWER_BERRIES,
    FOLLOWER_WATER,
    FOLLOWER_NAP,
    FOLLOWER_FLOWERS,
};

typedef struct FollowerWorld {
    struct FollowerEmote *bubble;
    OverworldPokemonHandle target, last;
    int x, z, facing;
    enum FollowerInterest kind;
    int idle, age, cooldown, scan;
    BOOL inspected, sniffed;
} FollowerWorld;

const FollowerWorld *FollowingPokemon_GetWorld(FieldSystem *field);
void FollowerWorld_Update(FieldSystem *field, FollowerWorld *world, MapObject *object, int species);
void FollowerWorld_Reset(FollowerWorld *world);
enum FollowerInterest FollowerWorld_Meeting(int species, int other, int distance, BOOL alarmed);

#endif
