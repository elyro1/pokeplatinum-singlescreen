#ifndef POKEPLATINUM_PORT_PEOPLE_SOCIAL_H
#define POKEPLATINUM_PORT_PEOPLE_SOCIAL_H

#include <nitro/types.h>

#include "struct_decls/map_object.h"

#include "field/field_system_decl.h"

enum PeopleNature {
    PEOPLE_FRIENDLY,
    PEOPLE_SHY,
    PEOPLE_CURIOUS,
    PEOPLE_PLAYFUL,
    PEOPLE_MUSICAL,
    PEOPLE_BRISK,
    PEOPLE_NATURE_COUNT,
};

typedef struct SocialHabits {
    u8 visitPercent, pairPercent;
    u16 rest; // Frames at 30 Hz between exchanges.
} SocialHabits;

extern const SocialHabits gSocialHabits[PEOPLE_NATURE_COUNT];

enum SocialAction {
    SOCIAL_NONE,
    SOCIAL_CHAT,
    SOCIAL_JOKE,
    SOCIAL_DUET,
    SOCIAL_DIRECTIONS,
    SOCIAL_PASSING,
    SOCIAL_HELLO,
    SOCIAL_IDLE,
};

enum SocialSymbol {
    SOCIAL_SILENT,
    SOCIAL_DOTS,
    SOCIAL_QUESTION,
    SOCIAL_NOTE,
    SOCIAL_SMILE,
};

typedef struct SocialPose {
    int nature, action;
    int other; // Local ID, -1 for the player, -2 when alone.
    int dir, symbol;
    fx32 lift;
    s16 lean;
} SocialPose;

int PeopleSocial_Resident(int map, int localID);
int PeopleSocial_Traveller(int person, u32 trip);
void PeopleSocial_Reset(void);
void PeopleSocial_Update(FieldSystem *field);
const SocialPose *PeopleSocial_Get(const MapObject *object);
void PeopleSocial_Draw(FieldSystem *field);

#endif
