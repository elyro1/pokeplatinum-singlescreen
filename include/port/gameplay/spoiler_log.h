#ifndef POKEPLATINUM_PORT_GAMEPLAY_SPOILER_LOG_H
#define POKEPLATINUM_PORT_GAMEPLAY_SPOILER_LOG_H

#include <nitro/types.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Writes what the loaded run's randomizers picked (starters, gym leaders, wild Pokemon by location and the
// species map) to a text file next to the save. path receives its name.
BOOL SpoilerLog_Write(char *path, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
