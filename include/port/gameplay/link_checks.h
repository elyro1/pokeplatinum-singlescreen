#ifndef POKEPLATINUM_PORT_LINK_CHECKS_H
#define POKEPLATINUM_PORT_LINK_CHECKS_H

#include <nitro/types.h>

#include "constants/charcode.h"

#include "communication_system.h"
#include "narc.h"
#include "trainer_info.h"

// Checks for data received from another game, which can hold any value.
// REJECT ends the session with a communication error: the data is broken.
// IGNORE drops the packet: it is valid, but arrived when nothing can use it.
#ifdef SDK_PORT
#define LINK_REJECT_UNLESS(cond)    \
    do {                            \
        if (!(cond)) {              \
            CommSys_RejectPacket(); \
            return;                 \
        }                           \
    } while (0)
#define LINK_REJECT_UNLESS_RET(cond, ret) \
    do {                                  \
        if (!(cond)) {                    \
            CommSys_RejectPacket();       \
            return ret;                   \
        }                                 \
    } while (0)
#define LINK_IGNORE_UNLESS(cond) \
    do {                         \
        if (!(cond)) {           \
            return;              \
        }                        \
    } while (0)
#else
#define LINK_REJECT_UNLESS(cond)          ((void)0)
#define LINK_REJECT_UNLESS_RET(cond, ret) ((void)0)
#define LINK_IGNORE_UNLESS(cond)          ((void)0)
#endif

// Names are copied up to their terminator, and the gender selects sprites.
static inline void LinkCheck_FixTrainerInfo(TrainerInfo *info)
{
    info->name[TRAINER_NAME_LEN] = CHAR_EOS;

    if (info->gender > 1) {
        info->gender = 0;
    }
}

static inline BOOL LinkCheck_AllBelow(const u16 *values, int count, u32 limit)
{
    for (int i = 0; i < count; i++) {
        if (values[i] >= limit) {
            return FALSE;
        }
    }

    return TRUE;
}

// IDs from a partner that are read as archive members: an unknown one would load garbage.
static inline BOOL LinkCheck_AreArchiveMembers(const u16 *ids, int count, enum NarcID narcID)
{
    NARC *narc = NARC_ctor(narcID, HEAP_ID_FIELD2);
    int fileCount = NARC_GetFileCount(narc);
    NARC_dtor(narc);

    return LinkCheck_AllBelow(ids, count, fileCount);
}

#endif // POKEPLATINUM_PORT_LINK_CHECKS_H
