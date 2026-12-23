#ifndef POKEPLATINUM_FIELD_TRACKS_H
#define POKEPLATINUM_FIELD_TRACKS_H

#include "field/field_system_decl.h"

// Draws the footprints of wild_tracks.h and wild_scenes.h pressed into the ground, in the shape that the Pokédex
// shows. sun is 0 to 1, for the lit edge. Returns the number drawn.
int FieldTracks_Draw(FieldSystem *field, float sun);

#endif
