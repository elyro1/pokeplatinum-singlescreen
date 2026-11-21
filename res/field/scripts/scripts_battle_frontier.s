#include "macros/scrcmd.inc"
#include "res/text/bank/battle_frontier.h"
#include "res/text/bank/menu_entries.h"
#include "res/field/events/events_battle_frontier.h"


    ScriptEntry BattleFrontier_Dummy1
    ScriptEntry BattleFrontier_NinjaBoy
    ScriptEntry BattleFrontier_BlackBelt
    ScriptEntry BattleFrontier_Idol
    ScriptEntry BattleFrontier_AceTrainerSnowF
    ScriptEntry BattleFrontier_Twin
    ScriptEntry BattleFrontier_ParasolLady
    ScriptEntry BattleFrontier_ExpertM
    ScriptEntry BattleFrontier_ExpertF
    ScriptEntry BattleFrontier_Waitress
    ScriptEntry BattleFrontier_Cowgirl
    ScriptEntry BattleFrontier_Roughneck
    ScriptEntry BattleFrontier_PokefanM
    ScriptEntry BattleFrontier_Collector
    ScriptEntry BattleFrontier_Gentleman
    ScriptEntry BattleFrontier_AceTrainerM2
    ScriptEntry BattleFrontier_Picnicker
    ScriptEntry BattleFrontier_PokemonBreederF
    ScriptEntry BattleFrontier_AceTrainerM1
    ScriptEntry BattleFrontier_SchoolKidM
    ScriptEntry BattleFrontier_Fisherman
    ScriptEntry BattleFrontier_TuberM
    ScriptEntry BattleFrontier_AttendantSouthwest
    ScriptEntry BattleFrontier_ScratchOffCards_Unused
    ScriptEntry BattleFrontier_AttendantSoutheast
    ScriptEntry BattleFrontier_TrainerTipsSignpostBattleTower
    ScriptEntry BattleFrontier_TrainerTipsSignpostBattleHall
    ScriptEntry BattleFrontier_TrainerTipsSignpostBattleCastle
    ScriptEntry BattleFrontier_TrainerTipsSignpostBattleArcade
    ScriptEntry BattleFrontier_TrainerTipsSignpostBattleFactory
    ScriptEntry BattleFrontier_StatueWest
    ScriptEntry BattleFrontier_StatueEast
    ScriptEntry BattleFrontier_ScaleModel
    ScriptEntry BattleFrontier_CoordEvent_EnterBattleHall
    ScriptEntry BattleFrontier_CoordEvent_EnterBattleCastle
    ScriptEntry BattleFrontier_CoordEvent_EnterBattleArcade
    ScriptEntry BattleFrontier_CoordEvent_EnterBattleFactory
    ScriptEntry BattleFrontier_OnTransition
    ScriptEntryEnd

BattleFrontier_OnTransition:
    SetFlag FLAG_HIDE_BATTLE_HALL_MAJOR_NPC
    CheckTVInterviewEligible TV_PROGRAM_SEGMENT_BATTLE_FRONTIER_FRONTLINE_NEWS_MULTI, VAR_MAP_LOCAL_0x00
    GoToIfEq VAR_MAP_LOCAL_0x00, FALSE, BattleFrontier_HideReporter
    GetBattleFrontierReporterPosition VAR_MAP_LOCAL_0x01, VAR_MAP_LOCAL_0x02, VAR_MAP_LOCAL_0x03, VAR_MAP_LOCAL_0x04
    SetObjectEventPos LOCALID_REPORTER, VAR_MAP_LOCAL_0x01, VAR_MAP_LOCAL_0x02
    SetObjectEventDir LOCALID_REPORTER, VAR_MAP_LOCAL_0x03
    SetObjectEventMovementType LOCALID_REPORTER, VAR_MAP_LOCAL_0x04
    ClearFlag FLAG_HIDE_BATTLE_FRONTIER_REPORTER
    End

BattleFrontier_HideReporter:
    SetFlag FLAG_HIDE_BATTLE_FRONTIER_REPORTER
    End

BattleFrontier_NinjaBoy:
    NPCMessage BattleFrontier_Text_HeightIsSymbolOfChallenge
    End

BattleFrontier_BlackBelt:
    NPCMessage BattleFrontier_Text_TeamUpWithFriend
    End

BattleFrontier_Idol:
    NPCMessage BattleFrontier_Text_LearnAboutPokemon
    End

BattleFrontier_AceTrainerSnowF:
    NPCMessage BattleFrontier_Text_BattleWithWorldsBest
    End

BattleFrontier_Twin:
    NPCMessage BattleFrontier_Text_MostImportantIsLady
    End

BattleFrontier_ParasolLady:
    NPCMessage BattleFrontier_Text_PokemonAlwaysWithMe
    End

BattleFrontier_ExpertM:
    NPCMessage BattleFrontier_Text_StoryBehindEveryPokemon
    End

BattleFrontier_ExpertF:
    NPCMessage BattleFrontier_Text_BeenTogetherLongTime
    End

BattleFrontier_Waitress:
    NPCMessage BattleFrontier_Text_ExpectSoMuchFromMaid
    End

BattleFrontier_Cowgirl:
    NPCMessage BattleFrontier_Text_StrongIsWeak
    End

BattleFrontier_Roughneck:
    NPCMessage BattleFrontier_Text_ThoseWhoLoveBattling
    End

BattleFrontier_PokefanM:
    NPCMessage BattleFrontier_Text_HowManyYears
    End

BattleFrontier_Collector:
    NPCMessage BattleFrontier_Text_CommandInConfidence
    End

BattleFrontier_Gentleman:
    NPCMessage BattleFrontier_Text_TreatEveryBattleAsLast
    End

BattleFrontier_AceTrainerM2:
    NPCMessage BattleFrontier_Text_CantOverlookSingleDetail
    End

BattleFrontier_Picnicker:
    NPCMessage BattleFrontier_Text_LookForWhoToBlame
    End

BattleFrontier_PokemonBreederF:
    NPCMessage BattleFrontier_Text_WinToChallengeTheBoss
    End

BattleFrontier_AceTrainerM1:
    NPCMessage BattleFrontier_Text_WayOfPokemonIsDeep
    End

BattleFrontier_SchoolKidM:
    NPCMessage BattleFrontier_Text_WinningWithRentalPokemon
    End

BattleFrontier_Fisherman:
    NPCMessage BattleFrontier_Text_MagikarpHasShotAtNo1
    End

BattleFrontier_TuberM:
    NPCMessage BattleFrontier_Text_RideEbbsAndFlows
    End

BattleFrontier_AttendantSouthwest:
    PlaySE SE_CONFIRM_sseq_3
    LockAll
    FacePlayer
    Message BattleFrontier_Text_TradeBPForPrizes
    CheckBPShopMonGroup BP_SHOP_MON_ANY_GROUP, VAR_RESULT
    GoToIfEq VAR_RESULT, TRUE, BattleFrontier_ItemsOrPokemon
    CloseMessageWithoutErasing
    PokeMartFrontier MART_FRONTIER_ID_EXCHANGE_SERVICE_CORNER_LEFT
    ReleaseAll
    End

@ bpShopStarters/Legendaries/Mythicals
BattleFrontier_ItemsOrPokemon:
    InitLocalTextMenu 31, 9, 0, VAR_RESULT
    SetMenuXOriginToRight
    AddMenuEntryImm BattleFrontier_Text_MenuItems, 0
    AddMenuEntryImm BattleFrontier_Text_MenuPokemon, 1
    AddMenuEntryImm BattleFrontier_Text_MenuExit, 2
    ShowMenu
    GoToIfEq VAR_RESULT, 0, BattleFrontier_ExchangeItems
    GoToIfEq VAR_RESULT, 1, BattleFrontier_ExchangePokemon
    GoTo BattleFrontier_PleaseComeAgain

BattleFrontier_ExchangeItems:
    CloseMessageWithoutErasing
    PokeMartFrontierBuyList MART_FRONTIER_ID_EXCHANGE_SERVICE_CORNER_LEFT
    ReleaseAll
    End

BattleFrontier_ExchangePokemon:
    ShowBattlePoints 1, 1
BattleFrontier_PokemonGroupMenu:
    Message BattleFrontier_Text_WhichKindOfPokemon
    InitLocalTextMenu 31, 9, 0, VAR_RESULT
    SetMenuXOriginToRight
    CheckBPShopMonGroup BP_SHOP_MON_STARTERS, VAR_0x8008
    CallIfEq VAR_0x8008, TRUE, BattleFrontier_AddStartersEntry
    CheckBPShopMonGroup BP_SHOP_MON_LEGENDARIES, VAR_0x8008
    CallIfEq VAR_0x8008, TRUE, BattleFrontier_AddLegendariesEntry
    CheckBPShopMonGroup BP_SHOP_MON_MYTHICALS, VAR_0x8008
    CallIfEq VAR_0x8008, TRUE, BattleFrontier_AddMythicalsEntry
    AddMenuEntryImm BattleFrontier_Text_MenuExit, BP_SHOP_MON_GROUP_COUNT
    ShowMenu
    GoToIfGe VAR_RESULT, BP_SHOP_MON_GROUP_COUNT, BattleFrontier_HideBPPleaseComeAgain
    SetVar VAR_0x8004, VAR_RESULT
BattleFrontier_PokemonListMenu:
    Message BattleFrontier_Text_WhichPokemon
    InitGlobalTextListMenu 31, 1, 0, VAR_RESULT
    SetMenuXOriginToRight
    AddBPShopMonEntries VAR_0x8004, MenuEntries_Text_UnusedPrizeExchange_Prize
    AddListMenuEntry MenuEntries_Text_UnusedPrizeExchange_NoThanks, 100
    ShowListMenu
    GoToIfGe VAR_RESULT, 100, BattleFrontier_PokemonGroupMenu
    SetVar VAR_0x8005, VAR_RESULT
    GetBPShopMon VAR_0x8004, VAR_0x8005, VAR_0x8006, VAR_0x8007
    BufferSpeciesNameFromVar 0, VAR_0x8006, 0, 0
    BufferVarPaddingDigits 1, VAR_0x8007, PADDING_MODE_NONE, 3
    Message BattleFrontier_Text_YouveChosenPokemon
    ShowYesNoMenu VAR_RESULT
    GoToIfEq VAR_RESULT, MENU_NO, BattleFrontier_PokemonListMenu
    CheckBattlePoints VAR_0x8007, VAR_RESULT
    GoToIfEq VAR_RESULT, FALSE, BattleFrontier_NotEnoughBPForPokemon
    GetPartyCount VAR_RESULT
    GoToIfEq VAR_RESULT, 6, BattleFrontier_NoRoomForPokemon
    GiveBPShopMon VAR_0x8004, VAR_0x8005, VAR_RESULT
    GoToIfEq VAR_RESULT, FALSE, BattleFrontier_NoRoomForPokemon
    RemoveBattlePoints VAR_0x8007
    UpdateBPDisplay
    PlayFanfare SEQ_FANFA4_sseq
    BufferSpeciesNameFromVar 0, VAR_0x8006, 0, 0
    BufferPlayerName 1
    Message BattleFrontier_Text_PlayerReceivedPokemon
    WaitFanfare
    AskForNickname BattleFrontier_Text_NicknamePokemon, VAR_RESULT
    GoToIfEq VAR_RESULT, MENU_YES, BattleFrontier_NicknamePokemon
    GoTo BattleFrontier_PokemonListMenu

BattleFrontier_NicknamePokemon:
    CloseMessage
    HideBattlePoints
    GetPartyCount VAR_0x8008
    SubVar VAR_0x8008, 1
    FadeScreenOut
    WaitFadeScreen
    OpenPokemonNamingScreen VAR_0x8008, VAR_RESULT
    CallIfNe VAR_RESULT, 1, BattleFrontier_IncrementRecordPokemonNicknamed
    FadeScreenIn
    WaitFadeScreen
    ReleaseAll
    End

BattleFrontier_IncrementRecordPokemonNicknamed:
    IncrementGameRecord RECORD_POKEMON_NICKNAMED
    Return

BattleFrontier_AddStartersEntry:
    AddMenuEntryImm BattleFrontier_Text_MenuStarters, BP_SHOP_MON_STARTERS
    Return

BattleFrontier_AddLegendariesEntry:
    AddMenuEntryImm BattleFrontier_Text_MenuLegendaries, BP_SHOP_MON_LEGENDARIES
    Return

BattleFrontier_AddMythicalsEntry:
    AddMenuEntryImm BattleFrontier_Text_MenuMythicals, BP_SHOP_MON_MYTHICALS
    Return

BattleFrontier_NotEnoughBPForPokemon:
    Message BattleFrontier_Text_NotEnoughBPForPokemon
    WaitButton
    GoTo BattleFrontier_PokemonListMenu

BattleFrontier_NoRoomForPokemon:
    Message BattleFrontier_Text_NoRoomForPokemon
    WaitButton
BattleFrontier_HideBPPleaseComeAgain:
    HideBattlePoints
BattleFrontier_PleaseComeAgain:
    Message BattleFrontier_Text_PleaseComeAgain
    WaitButton
    CloseMessage
    ReleaseAll
    End

BattleFrontier_ScratchOffCards_Unused:
    PlaySE SE_CONFIRM_sseq_3
    LockAll
    FacePlayer
    FadeScreenOut
    WaitFadeScreen
    OpenScratchOffCardsApp
    ReturnToField
    FadeScreenIn
    WaitFadeScreen
    ReleaseAll
    End

BattleFrontier_AttendantSoutheast:
    PlaySE SE_CONFIRM_sseq_3
    LockAll
    FacePlayer
    Message BattleFrontier_Text_TradeBPForPrizes2
    CloseMessageWithoutErasing
    PokeMartFrontier MART_FRONTIER_ID_EXCHANGE_SERVICE_CORNER_RIGHT
    ReleaseAll
    End

BattleFrontier_TrainerTipsSignpostBattleTower:
    ShowLandmarkSign BattleFrontier_Text_SignBattleTower
    End

BattleFrontier_TrainerTipsSignpostBattleHall:
    ShowLandmarkSign BattleFrontier_Text_SignBattleHall
    End

BattleFrontier_TrainerTipsSignpostBattleCastle:
    ShowLandmarkSign BattleFrontier_Text_SignBattleCastle
    End

BattleFrontier_TrainerTipsSignpostBattleArcade:
    ShowLandmarkSign BattleFrontier_Text_SignBattleArcade
    End

BattleFrontier_TrainerTipsSignpostBattleFactory:
    ShowLandmarkSign BattleFrontier_Text_SignBattleFactory
    End

BattleFrontier_StatueWest:
    EventMessage BattleFrontier_Text_StatueRepresentsTrainer
    End

BattleFrontier_StatueEast:
    EventMessage BattleFrontier_Text_TitleBoastfulOfCapture
    End

BattleFrontier_ScaleModel:
    EventMessage BattleFrontier_Text_ScaleModelBattleFrontier
    End

BattleFrontier_CoordEvent_EnterBattleHall:
    LockAll
    ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleHall
    WaitMovement
    PlaySE SEQ_SE_DP_KAIDAN2_sseq
    FadeScreenOut
    WaitFadeScreen
    Warp MAP_HEADER_BATTLE_HALL, 25, 9, DIR_WEST
    FadeScreenIn
    WaitFadeScreen
    End

    .balign 4, 0
BattleFrontier_Movement_PlayerEnterBattleHall:
    WalkFastWest 5
    EndMovement

BattleFrontier_CoordEvent_EnterBattleCastle:
    LockAll
    ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleCastle
    WaitMovement
    PlaySE SEQ_SE_DP_KAIDAN2_sseq
    FadeScreenOut
    WaitFadeScreen
    Warp MAP_HEADER_BATTLE_CASTLE, 21, 9, DIR_WEST
    FadeScreenIn
    WaitFadeScreen
    End

    .balign 4, 0
BattleFrontier_Movement_PlayerEnterBattleCastle:
    WalkFastWest 6
    EndMovement

BattleFrontier_CoordEvent_EnterBattleArcade:
    LockAll
    ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleArcade
    WaitMovement
    PlaySE SEQ_SE_DP_KAIDAN2_sseq
    FadeScreenOut
    WaitFadeScreen
    Warp MAP_HEADER_BATTLE_ARCADE, 1, 6, DIR_EAST
    FadeScreenIn
    WaitFadeScreen
    End

    .balign 4, 0
BattleFrontier_Movement_PlayerEnterBattleArcade:
    WalkFastEast 5
    EndMovement

BattleFrontier_CoordEvent_EnterBattleFactory:
    LockAll
    ApplyMovement LOCALID_PLAYER, BattleFrontier_Movement_PlayerEnterBattleFactory
    WaitMovement
    PlaySE SEQ_SE_DP_KAIDAN2_sseq
    FadeScreenOut
    WaitFadeScreen
    Warp MAP_HEADER_BATTLE_FACTORY, 1, 7, DIR_EAST
    FadeScreenIn
    WaitFadeScreen
    End

    .balign 4, 0
BattleFrontier_Movement_PlayerEnterBattleFactory:
    WalkFastEast 6
    EndMovement

BattleFrontier_Dummy1:
    End

    .balign 4, 0
