#ifndef POKEPLATINUM_PORT_SAFE_DIVISOR_H
#define POKEPLATINUM_PORT_SAFE_DIVISOR_H

// Dividing by 0 ends the game on PC. The DS's division returned the dividend (and a remainder of 0), as dividing by 1 does.
#define SAFE_DIVISOR(divisor) ((divisor) == 0 ? 1 : (divisor))

#endif // POKEPLATINUM_PORT_SAFE_DIVISOR_H
