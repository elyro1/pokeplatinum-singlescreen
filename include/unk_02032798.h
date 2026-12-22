#ifndef POKEPLATINUM_UNK_02032798_H
#define POKEPLATINUM_UNK_02032798_H

#include "struct_defs/comm_cmd_table.h"

void CommCmd_Init(const CommCmdTable *param0, int param1, void *param2);
void sub_020327E0(void);
#ifdef SDK_PORT
// Decides whether a command (>= 22) may run with the current context. CommCmd_Init removes it.
typedef BOOL (*CommCmdFilter)(int cmd, void *context);
void CommCmd_SetFilter(CommCmdFilter filter);
// Call before freeing a context, so that late packets don't reach it.
void CommCmd_ClearContext(void *context);
#else
#define CommCmd_ClearContext(context) ((void)0)
#endif
#ifdef PLATINUM_AUTOPLAY_TEST
int CommCmd_TableSize(void);
#endif
void CommCmd_Callback(int param0, int param1, int param2, void *param3);
int CommCmd_PacketSizeOf(int param0);
BOOL sub_020328D0(int param0);
void *sub_0203290C(int param0, int param1, int param2);
int CommPacketSizeOf_Variable(void);
int CommPacketSizeOf_Nothing(void);
int CommPacketSizeOf_NetId(void);

#endif // POKEPLATINUM_UNK_02032798_H
