#ifndef POKEPLATINUM_OV17_0223DAD0_H
#define POKEPLATINUM_OV17_0223DAD0_H

#include "overlay017/struct_ov17_02253084.h"
#include "overlay017/struct_ov17_0224DF54_sub1.h"

#include "overlay_manager.h"

int DanceCompetition_Init(ApplicationManager *appMan, int *param1);
int DanceCompetition_Main(ApplicationManager *appMan, int *param1);
int DanceCompetition_Exit(ApplicationManager *appMan, int *param1);
int ov17_0223F0BC(int param0, int param1);
// Whether a song sent by the host of a link contest is one of the game's, and the timings match it.
BOOL ContestDance_IsSong(const UnkStruct_ov17_02253084 *song, const UnkStruct_ov17_0224DF54_sub1 *state);
BOOL ContestDance_IsSongState(const UnkStruct_ov17_0224DF54_sub1 *state);

#endif // POKEPLATINUM_OV17_0223DAD0_H
