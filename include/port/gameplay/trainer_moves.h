#ifndef POKEPLATINUM_PORT_TRAINER_MOVES_H
#define POKEPLATINUM_PORT_TRAINER_MOVES_H

#include <nitro/types.h>

#include "constants/moves.h"

// The strongest attacks of different types that a Pokemon of this level learns by leveling up or from a TM or HM, for
// trainers the game has no data for. MOVE_NONE for what is left.
void TrainerMoves_Pick(u16 species, int form, int level, u16 moves[LEARNED_MOVES_MAX]);

#endif // POKEPLATINUM_PORT_TRAINER_MOVES_H
