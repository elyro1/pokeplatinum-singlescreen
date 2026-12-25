#ifndef POKEPLATINUM_PORT_PEOPLE_WALK_H
#define POKEPLATINUM_PORT_PEOPLE_WALK_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

#include "map_object.h"

// How townspeople (town_nights.h) and travellers (travellers.h) get about: finding a way, taking
// steps around whoever is there, and going through doors.

#define PEOPLE_PATH_MAX 160

typedef struct PeopleStep {
    BOOL moving;
    BOOL ghost; // Passes through whoever blocks the way; undone after the step.
    int blockedTicks;
} PeopleStep;

typedef enum PeopleStepResult {
    PEOPLE_STEP_BUSY, // Still on the last step, or held by a script
    PEOPLE_STEP_READY,
} PeopleStepResult;

// How far people can be seen from the player, plus the given tiles.
BOOL PeopleWalk_InView(FieldSystem *field, int x, int z, int margin);
// Whether the ground there is loaded.
BOOL PeopleWalk_IsLoaded(FieldSystem *field, int x, int z);
BOOL PeopleWalk_IsTaken(FieldSystem *field, const MapObject *self, int x, int z);
// Directions (DIR_*) from the object's tile to the goal, or 0 if there is no way of at most max steps.
// If the goal is too far away to be loaded, as close as they can get.
int PeopleWalk_FindPath(FieldSystem *field, const MapObject *object, int goalX, int goalZ, u8 *path, int max);

// Call once per update before the next step.
PeopleStepResult PeopleWalk_Finish(MapObject *object, PeopleStep *step);
// Starts a step; FALSE while somebody or something is in the way. After three seconds nothing is:
// nobody may lock the player in.
BOOL PeopleWalk_Step(FieldSystem *field, MapObject *object, PeopleStep *step, int dir, BOOL fast);
// The same into or out of a doorway, which counts as a wall.
void PeopleWalk_StepThroughDoor(MapObject *object, PeopleStep *step, int dir, BOOL fast);

// Opens the door at that tile: TRUE once it is open, or if there is none that opens. FALSE means ask
// again next update. It closes by itself soon after nobody has asked for it.
BOOL PeopleWalk_OpenDoor(FieldSystem *field, int x, int z);
void PeopleWalk_UpdateDoor(FieldSystem *field);
void PeopleWalk_OnFieldExit(FieldSystem *field);

#endif
