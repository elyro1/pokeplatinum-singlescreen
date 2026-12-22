#ifndef POKEPLATINUM_PORT_GAMEPLAY_PARTY_PC_H
#define POKEPLATINUM_PORT_GAMEPLAY_PARTY_PC_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

// partyMenuPC: the party menu may open the PC boxes here.
BOOL PartyPC_IsAvailable(FieldSystem *fieldSystem);

#endif
