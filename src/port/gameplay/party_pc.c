#include "port/gameplay/party_pc.h"

#include "generated/map_headers.h"

#include "field/field_system.h"
#include "port/gameplay/gameplay_config.h"
#include "port/gameplay/nuzlocke.h"

#include "map_header.h"
#include "player_avatar.h"
#include "savedata.h"
#include "system_flags.h"
#include "unk_0205B33C.h"
#include "vars_flags.h"

// Places whose challenge is the party you came with, and link rooms that fix it on entry.
static BOOL IsBlockedMap(u32 mapHeaderID)
{
    if (mapHeaderID >= MAP_HEADER_HEARTHOME_CITY_GYM_ENTRANCE_ROOM && mapHeaderID <= MAP_HEADER_HEARTHOME_CITY_DP_GYM_LEADER_ROOM) {
        return TRUE;
    }
    // The League's Pokemon Centers are outside this range.
    if (mapHeaderID >= MAP_HEADER_POKEMON_LEAGUE_ELEVATOR_TO_AARON_ROOM && mapHeaderID <= MAP_HEADER_POKEMON_LEAGUE_HALL_OF_FAME) {
        return TRUE;
    }
    if (mapHeaderID >= MAP_HEADER_BATTLE_TOWER && mapHeaderID <= MAP_HEADER_COMMUNICATION_CLUB_COLOSSEUM_4P) {
        return TRUE;
    }

    switch (mapHeaderID) {
    case MAP_HEADER_UNDERGROUND:
    case MAP_HEADER_CANALAVE_CITY_GYM:
    case MAP_HEADER_OREBURGH_CITY_GYM:
    case MAP_HEADER_ETERNA_CITY_GYM:
    case MAP_HEADER_ETERNA_CITY_DP_GYM:
    case MAP_HEADER_PASTORIA_CITY_GYM:
    case MAP_HEADER_VEILSTONE_CITY_GYM:
    case MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_1:
    case MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_2:
    case MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_3:
    case MAP_HEADER_SNOWPOINT_CITY_GYM:
    case MAP_HEADER_PAL_PARK:
    case MAP_HEADER_UNION_ROOM:
    case MAP_HEADER_BATTLE_TOWER_BATTLE_SALON:
    case MAP_HEADER_BATTLE_FACTORY:
    case MAP_HEADER_BATTLE_HALL:
    case MAP_HEADER_BATTLE_CASTLE:
    case MAP_HEADER_BATTLE_ARCADE:
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL PartyPC_IsAvailable(FieldSystem *fieldSystem)
{
    if (!GameplayConfig_Get()->partyMenuPC || IsBlockedMap(fieldSystem->location->mapHeaderID)) {
        return FALSE;
    }
    // A failed run is over, so its rules no longer apply.
    if (Nuzlocke_IsActive()) {
        return FALSE;
    }

    VarsFlags *varsFlags = SaveData_GetVarsFlags(fieldSystem->saveData);
    if (SystemFlag_CheckSafariGameActive(varsFlags) || SystemFlag_CheckInPalPark(varsFlags)) {
        return FALSE;
    }

    // Boxing the Pokemon you surf on would leave you stranded.
    return PlayerAvatar_GetPlayerState(fieldSystem->playerAvatar) != PLAYER_AVATAR_SURFING;
}
