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
    GetTravellerLine VAR_0x8004, VAR_0x8005
    MessageVar VAR_0x8004
    GoToIfEq VAR_0x8005, TRUE, Travellers_AskForBattle
Travellers_EndTalk:
    WaitButton
    CloseMessage
    ReleaseAll
    End

Travellers_AskForBattle:
    ShowYesNoMenu VAR_RESULT
    GoToIfEq VAR_RESULT, MENU_YES, Travellers_Battle
    GetRandom VAR_RESULT, 2
    GoToIfEq VAR_RESULT, 0, Travellers_OtherDecline
    Message Travellers_Text_Decline1
    GoTo Travellers_EndTalk

Travellers_OtherDecline:
    Message Travellers_Text_Decline2
    GoTo Travellers_EndTalk

Travellers_Battle:
    PrepareTravellerBattle VAR_0x8005
    PlayTrainerEncounterBGM VAR_0x8005
    Message Travellers_Text_Accept
    CloseMessage
    StartTrainerBattle VAR_0x8005
    CheckWonBattle VAR_RESULT
    GoToIfEq VAR_RESULT, FALSE, Travellers_LostBattle
    FinishTravellerBattle VAR_0x8004
    GoToIfEq VAR_0x8004, ITEM_NONE, Travellers_AfterBattle
    Message Travellers_Text_Gift
    SetVar VAR_0x8005, 1
    GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Travellers_AfterBattle
    Common_GiveItemQuantity
Travellers_AfterBattle:
    GetRandom VAR_RESULT, 2
    GoToIfEq VAR_RESULT, 0, Travellers_OtherFarewell
    Message Travellers_Text_After1
    GoTo Travellers_EndTalk

Travellers_OtherFarewell:
    Message Travellers_Text_After2
    GoTo Travellers_EndTalk

Travellers_LostBattle:
    BlackOutFromBattle
    ReleaseAll
    End
