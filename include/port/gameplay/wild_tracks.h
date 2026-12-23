#ifndef POKEPLATINUM_PORT_WILD_TRACKS_H
#define POKEPLATINUM_PORT_WILD_TRACKS_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

// Footprints in snow, sand and mud that lead to a rare Pokémon (the Living world setting). As with the
// herds, the world seed, the area and the time decide where they are; nothing is saved.
#define WILD_TRACK_CELL_TILES 32
#define WILD_TRACK_MIN_TILES  13
#define WILD_TRACK_MAX_TILES  26
#define WILD_TRACK_PRINTS     64
#define WILD_TRACK_TRAILS     8

enum WildTrackGround {
    WILD_TRACK_NO_GROUND, // nothing leaves a print here, or nobody can walk there
    WILD_TRACK_SNOW,
    WILD_TRACK_SAND,
    WILD_TRACK_MUD,
};

typedef struct WildTrackPrint {
    float x, y, z; // world units
    float headingX, headingZ;
    u8 left;
    u8 ground;
} WildTrackPrint;

typedef struct WildTrail {
    u32 key; // 0: unused
    int map; // the zone it is in
    int cellX, cellZ;
    int block; // WildHerd_TimeBlock
    u16 species;
    u8 level;
    u8 large; // prints of a giant
    int endX, endZ; // the tile the Pokémon is on
    int count; // 0: looked, but there is no trail here
    WildTrackPrint prints[WILD_TRACK_PRINTS]; // from the oldest to the freshest
} WildTrail;

// The trails around the player. Update is called while the player walks around.
void WildTracks_Update(FieldSystem *field, int viewWidth, int viewHeight);
void WildTracks_Clear(void);
const WildTrail *WildTracks_Get(int index); // up to WILD_TRACK_TRAILS; NULL for none
// The Pokémon was battled: nobody is at the end of the trail for the rest of its time.
void WildTracks_SetFound(u32 key);
BOOL WildTracks_IsFound(u32 key);

// The parts that don't need the game, for the tests.
typedef struct WildTrackMap {
    u8 ground[WILD_TRACK_CELL_TILES][WILD_TRACK_CELL_TILES]; // [z][x], enum WildTrackGround
    float height[WILD_TRACK_CELL_TILES][WILD_TRACK_CELL_TILES];
} WildTrackMap;

u32 WildTracks_Key(u32 seed, int map, int cellX, int cellZ, int timeBlock); // 0 when the cell has none now
// The attempt-th choice of what left the tracks; SPECIES_NONE when the zone has no tracks (left).
u16 WildTracks_Species(u32 key, int map, int attempt);
// Fills in the end and the prints. FALSE if the cell has no room for a trail.
BOOL WildTracks_Lay(u32 key, const WildTrackMap *map, WildTrail *trail);
// Prints along a line through count points, stride world units apart; the last point is not stepped on.
// ground and y are left to the caller.
int WildTracks_Walk(const float (*points)[2], int count, float stride, float width, WildTrackPrint *prints, int limit);

#endif
