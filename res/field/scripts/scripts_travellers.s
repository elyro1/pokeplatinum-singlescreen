#include "macros/scrcmd.inc"
#include "constants/scrcmd.h"
#include "res/text/bank/travellers.h"

@ See port/gameplay/travellers.h.

    ScriptEntry Travellers_Talk @ SCRIPT_TRAVELLERS_TALK
    ScriptEntryEnd

Travellers_Talk:
    PlaySE SE_CONFIRM_sseq_3
    LockAll
    FacePlayer
    GetTravellerLine VAR_0x8004
    MessageVar VAR_0x8004
    WaitButton
    CloseMessage
    ReleaseAll
    End
