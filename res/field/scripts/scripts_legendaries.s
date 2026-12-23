#include "macros/scrcmd.inc"
#include "constants/scrcmd.h"
#include "res/text/bank/legendaries.h"

@ See port/gameplay/legendaries.h. Other scripts come here with GoToScript once CheckLegendaryEvent says so.

    ScriptEntry Legendaries_MemberCard @ SCRIPT_LEGENDARIES_MEMBER_CARD
    ScriptEntry Legendaries_OaksLetter @ SCRIPT_LEGENDARIES_OAKS_LETTER
    ScriptEntry Legendaries_AzureFlute @ SCRIPT_LEGENDARIES_AZURE_FLUTE
    ScriptEntry Legendaries_BrainGift @ SCRIPT_LEGENDARIES_BRAIN_GIFT
    ScriptEntry Legendaries_OwedGifts @ SCRIPT_LEGENDARIES_OWED_GIFTS
    ScriptEntry Legendaries_Roamers @ SCRIPT_LEGENDARIES_ROAMERS
    ScriptEntry Legendaries_Hidden @ SCRIPT_LEGENDARIES_HIDDEN
    ScriptEntry Legendaries_Sleeper @ SCRIPT_LEGENDARIES_SLEEPER
    ScriptEntryEnd

Legendaries_MemberCard:
    PlaySE SE_CONFIRM_sseq_3
    LockAll
    FacePlayer
    Message Legendaries_Text_MemberCard
    SetVar VAR_0x8004, ITEM_MEMBER_CARD
    SetVar VAR_0x8005, 1
    GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Legendaries_BagIsFull
    Common_GiveItemQuantity
    Message Legendaries_Text_AboutMemberCard
    GoTo Legendaries_WaitAndEnd

Legendaries_OaksLetter:
    BufferPlayerName 0
    Message Legendaries_Text_OaksLetter
    SetVar VAR_0x8004, ITEM_OAKS_LETTER
    SetVar VAR_0x8005, 1
    GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Legendaries_BagIsFull
    Common_GiveItemQuantity
    CallIfEq VAR_SHAYMIN_EVENT_STATE, 0, Legendaries_StartShayminEvent
    Message Legendaries_Text_AboutOaksLetter
    GoTo Legendaries_WaitAndEnd

Legendaries_StartShayminEvent:
    SetVar VAR_SHAYMIN_EVENT_STATE, 1
    Return

Legendaries_AzureFlute:
    Message Legendaries_Text_AzureFlute
    SetVar VAR_0x8004, ITEM_AZURE_FLUTE
    SetVar VAR_0x8005, 1
    GoToIfCannotFitItem VAR_0x8004, VAR_0x8005, VAR_RESULT, Legendaries_BagIsFull
    Common_GiveItemQuantity
    Message Legendaries_Text_AboutAzureFlute
    GoTo Legendaries_WaitAndEnd

Legendaries_BagIsFull:
    Common_MessageBagIsFull
    GoTo Legendaries_End

Legendaries_WaitAndEnd:
    WaitButton
Legendaries_End:
    CloseMessage
    ReleaseAll
    End

@ Runs in the lobby script's CallCommonScript, with its message box open.
Legendaries_BrainGift:
    GiveBrainGift LEGENDARY_EVENT_BRAIN_GIFT_HERE, VAR_0x8009, VAR_0x800A
    CallIfEq VAR_0x8009, SPECIES_MEW, Legendaries_MessageTower
    CallIfEq VAR_0x8009, SPECIES_CELEBI, Legendaries_MessageHall
    CallIfEq VAR_0x8009, SPECIES_JIRACHI, Legendaries_MessageArcade
    CallIfEq VAR_0x8009, SPECIES_DEOXYS, Legendaries_MessageFactory
    CallIfEq VAR_0x8009, SPECIES_MANAPHY, Legendaries_MessageCastle
    GoToIfEq VAR_0x800A, BRAIN_GIFT_NO_ROOM, Legendaries_BrainGiftKept
    Call Legendaries_ReceivedPokemon
    ReturnCommonScript
    End

Legendaries_BrainGiftKept:
    Message Legendaries_Text_KeptForLater
    ReturnCommonScript
    End

Legendaries_MessageTower:
    Message Legendaries_Text_BrainTower
    Return

Legendaries_MessageHall:
    Message Legendaries_Text_BrainHall
    Return

Legendaries_MessageArcade:
    Message Legendaries_Text_BrainArcade
    Return

Legendaries_MessageFactory:
    Message Legendaries_Text_BrainFactory
    Return

Legendaries_MessageCastle:
    Message Legendaries_Text_BrainCastle
    Return

Legendaries_ReceivedPokemon:
    BufferPlayerName 0
    BufferSpeciesNameFromVar 1, VAR_0x8009, 0, 0
    PlayFanfare SEQ_FANFA4_sseq
    Message Legendaries_Text_ReceivedPokemon
    WaitFanfare
    WaitButton
    CallIfEq VAR_0x800A, BRAIN_GIFT_TO_PC, Legendaries_SentToPC
    Return

Legendaries_SentToPC:
    Message Legendaries_Text_SentToPC
    Return

@ The Exchange Service Corner: every gold print whose mythical wasn't received
Legendaries_OwedGifts:
    BufferPlayerName 0
    Message Legendaries_Text_OwedGifts
Legendaries_NextOwedGift:
    GiveBrainGift LEGENDARY_EVENT_BRAIN_GIFT, VAR_0x8009, VAR_0x800A
    GoToIfEq VAR_0x8009, SPECIES_NONE, Legendaries_OwedGiftsDone
    GoToIfEq VAR_0x800A, BRAIN_GIFT_NO_ROOM, Legendaries_OwedGiftsNoRoom
    Call Legendaries_ReceivedPokemon
    GoTo Legendaries_NextOwedGift

Legendaries_OwedGiftsDone:
    Message Legendaries_Text_EnjoyThem
    GoTo Legendaries_WaitAndEnd

Legendaries_OwedGiftsNoRoom:
    Message Legendaries_Text_NoRoom
    GoTo Legendaries_WaitAndEnd

Legendaries_Roamers:
    SendOutRoamers VAR_RESULT
    GoToIfEq VAR_RESULT, ROAMERS_BEASTS, Legendaries_BeastsRoam
    GoToIfEq VAR_RESULT, ROAMERS_LATIS, Legendaries_LatisRoam
    Message Legendaries_Text_RoamersReturn
    GoTo Legendaries_WaitAndEnd

Legendaries_BeastsRoam:
    Message Legendaries_Text_BeastsRoam
    GoTo Legendaries_WaitAndEnd

Legendaries_LatisRoam:
    Message Legendaries_Text_LatisRoam
    GoTo Legendaries_WaitAndEnd

Legendaries_Hidden:
    PlaySE SE_CONFIRM_sseq_3
    LockAll
    FacePlayer
    GetHiddenLegendary VAR_0x8009
    PlayCry VAR_0x8009
    CallIfEq VAR_0x8009, SPECIES_LUGIA, Legendaries_LugiaCry
    CallIfEq VAR_0x8009, SPECIES_HO_OH, Legendaries_HoOhCry
    CallIfEq VAR_0x8009, SPECIES_GROUDON, Legendaries_GroudonCry
    CallIfEq VAR_0x8009, SPECIES_KYOGRE, Legendaries_KyogreCry
    CallIfEq VAR_0x8009, SPECIES_RAYQUAZA, Legendaries_RayquazaCry
    CallIfEq VAR_0x8009, SPECIES_MEWTWO, Legendaries_MewtwoCry
    WaitCry
    CloseMessage
    StartHiddenLegendaryBattle VAR_LAST_TALKED, 70
    FinishHiddenLegendaryBattle VAR_RESULT
    GoToIfEq VAR_RESULT, HIDDEN_LEGENDARY_LOST, Legendaries_HiddenLost
    GoToIfEq VAR_RESULT, HIDDEN_LEGENDARY_GONE, Legendaries_HiddenGone
    ReleaseAll
    End

Legendaries_HiddenLost:
    BlackOutFromBattle
    ReleaseAll
    End

Legendaries_HiddenGone:
    BufferSpeciesNameFromVar 0, VAR_0x8009, 0, 0
    Message Legendaries_Text_Disappeared
    GoTo Legendaries_WaitAndEnd

@ port/gameplay/wild_scenes.h
Legendaries_Sleeper:
    PlaySE SE_CONFIRM_sseq_3
    LockAll
    GetSleeper VAR_0x8009
    BufferSpeciesNameFromVar 0, VAR_0x8009, 0, 0
    Message Legendaries_Text_Sleeper
    ShowYesNoMenu VAR_RESULT
    GoToIfEq VAR_RESULT, MENU_NO, Legendaries_End
    Message Legendaries_Text_SleeperShaken
    PlayCry VAR_0x8009
    WaitCry
    CloseMessage
    StartSleeperBattle
    FinishSleeperBattle VAR_RESULT
    GoToIfEq VAR_RESULT, HIDDEN_LEGENDARY_LOST, Legendaries_HiddenLost
    GoToIfEq VAR_RESULT, HIDDEN_LEGENDARY_GONE, Legendaries_SleeperGone
    ReleaseAll
    End

Legendaries_SleeperGone:
    BufferSpeciesNameFromVar 0, VAR_0x8009, 0, 0
    Message Legendaries_Text_SleeperGone
    GoTo Legendaries_WaitAndEnd

Legendaries_LugiaCry:
    Message Legendaries_Text_LugiaCry
    Return

Legendaries_HoOhCry:
    Message Legendaries_Text_HoOhCry
    Return

Legendaries_GroudonCry:
    Message Legendaries_Text_GroudonCry
    Return

Legendaries_KyogreCry:
    Message Legendaries_Text_KyogreCry
    Return

Legendaries_RayquazaCry:
    Message Legendaries_Text_RayquazaCry
    Return

Legendaries_MewtwoCry:
    Message Legendaries_Text_MewtwoCry
    Return

    .balign 4, 0
