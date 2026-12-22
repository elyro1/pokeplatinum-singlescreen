#ifndef POKEPLATINUM_PORT_LOCAL_LINK_H
#define POKEPLATINUM_PORT_LOCAL_LINK_H

#include <simulator/sim_net.h>
#include "constants/charcode.h"
#include "constants/pokemon.h"
#include "constants/string.h"
#include "party.h"
#include "pokemon.h"
#include "save_player.h"
#include "trainer_info.h"

static inline void LocalLink_TrainerName(SaveData *saveData, char *out)
{
    const charcode_t *name = TrainerInfo_Name(SaveData_GetTrainerInfo(saveData));
    int i = 0;
    for (; i < TRAINER_NAME_LEN && name[i] != CHAR_EOS; i++) {
        charcode_t c = name[i];
        if (c >= CHAR_A && c <= CHAR_Z) out[i] = 'A' + c - CHAR_A;
        else if (c >= CHAR_a && c <= CHAR_z) out[i] = 'a' + c - CHAR_a;
        else if (c >= CHAR_0 && c <= CHAR_9) out[i] = '0' + c - CHAR_0;
        else out[i] = c == CHAR_SPACE ? ' ' : '?';
    }
    out[i] = 0;
}

// A party from another game: the counts are used as array bounds everywhere.
static inline BOOL LocalLink_IsValidParty(const Party *party, int minimum)
{
    // Battle Frontier parties are created with a smaller capacity.
    if (party->capacity > MAX_PARTY_SIZE || party->currentCount < minimum || party->currentCount > party->capacity) {
        return FALSE;
    }

    for (int i = 0; i < party->currentCount; i++) {
        if (!Pokemon_IsValidFromLink(&party->pokemon[i])) {
            return FALSE;
        }
    }

    return TRUE;
}

#endif
