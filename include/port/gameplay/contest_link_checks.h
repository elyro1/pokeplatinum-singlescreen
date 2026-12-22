#ifndef POKEPLATINUM_PORT_CONTEST_LINK_CHECKS_H
#define POKEPLATINUM_PORT_CONTEST_LINK_CHECKS_H

#include <nitro/types.h>

#include "contest.h"

// Whether a round packet from the other game (queue header plus state) can be used as is.
// The state holds contestant and judge IDs that index arrays all over the round.
BOOL ContestLink_IsValidRoundPacket(const Contest *contest, int netId, const void *packet, int size);

#endif // POKEPLATINUM_PORT_CONTEST_LINK_CHECKS_H
