// Broken-packet test: hands the running game packets as if another player had sent them.
// Test builds only (-Dautoplay_tests=true); driven by tools/scripts/test_link_packets.py.
#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/common_interface_defs.h>
#endif

#include "port/debug/autoplay_test.h"

#include "comm_manager.h"
#include "communication_system.h"
#include "unk_02032798.h"
#include "unk_0203266C.h"

#define FIRST_TABLE_CMD  22
#define MAX_CMDS         256
#define SAMPLES          4
#define MAX_PAYLOAD      0x6000
#define PACKETS_LOGGED   48 // bytes of a payload in the log

typedef struct {
    u8 *data;
    int size;
} Sample;

static Sample sSamples[MAX_CMDS][SAMPLES];
static unsigned sSampleCount[MAX_CMDS];
static const void *sSampleTable;
static unsigned sTotal, sTotalRejected;
static u64 sSeed;
static int sPerFrame;
static BOOL sSending;
static int sLastCommand;

// A packet whose second half comes some frames later, when its screen may be gone.
static u8 sLate[MAX_PAYLOAD + 3];
static int sLateNetId, sLateCmd, sLateSize, sLateFrames;

// Built-in commands another player can send without simply leaving the session.
static const u8 sBuiltinCmds[] = { 3, 4, 6, 7, 16, 18, 19, 20 };

static u32 Random(u32 limit)
{
    // xorshift64*, so that a seed repeats a run
    sSeed ^= sSeed >> 12;
    sSeed ^= sSeed << 25;
    sSeed ^= sSeed >> 27;
    return (u32)((sSeed * 0x2545F4914F6CDD1DULL) >> 33) % limit;
}

void LinkFuzz_Start(unsigned seed, int perFrame)
{
    sSeed = 0x9E3779B97F4A7C15ULL * (seed + 1);
    sPerFrame = perFrame;
    fprintf(stderr, "[link-fuzz] start: seed %u, %d per frame\n", seed, perFrame);
}

void LinkFuzz_Stop(void)
{
    sPerFrame = 0;
    fprintf(stderr, "[link-fuzz] stop\n");
}

// Real packets are what the broken ones are made from.
void LinkFuzz_Record(const void *table, int cmd, int size, const void *data)
{
    sLastCommand = cmd;

    if (sSending || cmd < 0 || cmd >= MAX_CMDS || size <= 0 || size > MAX_PAYLOAD || data == NULL) {
        return;
    }

    if (table != sSampleTable) {
        // The same number means another command in another table.
        memset(&sSampleCount[FIRST_TABLE_CMD], 0, sizeof(sSampleCount) - FIRST_TABLE_CMD * sizeof(sSampleCount[0]));
        sSampleTable = table;
    }

    Sample *sample = &sSamples[cmd][sSampleCount[cmd]++ % SAMPLES];
    sample->data = realloc(sample->data, size);
    sample->size = size;
    memcpy(sample->data, data, size);
}

static int PickPayload(int cmd, u8 *data)
{
    unsigned count = sSampleCount[cmd] < SAMPLES ? sSampleCount[cmd] : SAMPLES;
    const Sample *sample = count && Random(100) < 70 ? &sSamples[cmd][Random(count)] : NULL;
    int size = CommCmd_PacketSizeOf(cmd);

    if (size == PACKET_SIZE_VARIABLE) {
        if (sample && Random(100) < 85) {
            size = sample->size;
        } else {
            size = Random(100) < 80 ? Random(65) : Random(MAX_PAYLOAD);
        }
    }

    if (size > MAX_PAYLOAD) {
        size = MAX_PAYLOAD;
    }

    BOOL small = Random(100) < 70;

    for (int i = 0; i < size; i++) {
        data[i] = small ? Random(9) : Random(256);
    }

    if (sample) {
        static const u8 edges[] = { 0, 1, 4, 5, 6, 7, 8, 0x7f, 0x80, 0xfe, 0xff };
        memcpy(data, sample->data, size < sample->size ? size : sample->size);

        for (int n = size ? 1 + Random(4) : 0; n > 0; n--) {
            data[Random(size)] = Random(2) ? edges[Random(NELEMS(edges))] : Random(256);
        }
    }

    return size;
}

static void Log(int netId, int cmd, const u8 *data, int size)
{
    fprintf(stderr, "[link-fuzz] #%u net %d cmd %d size %d:", sTotal, netId, cmd, size);

    for (int i = 0; i < size && i < PACKETS_LOGGED; i++) {
        fprintf(stderr, " %02x", data[i]);
    }

    fprintf(stderr, "\n");
}

static void Send(int slot, int netId, const u8 *packet, int size, BOOL isStart)
{
    sSending = TRUE;

    if (CommSys_InjectPacket(slot, netId, packet, size, isStart)) {
        sTotalRejected++;
        fprintf(stderr, "[link-fuzz] rejected\n");
    }

    sSending = FALSE;
}

static void SendOne(void)
{
    static u8 packet[MAX_PAYLOAD + 3];
    int count = CommCmd_TableSize();
    int choice = Random(100);
    int cmd = FIRST_TABLE_CMD + (int)Random(count);

    if (choice < 7) {
        cmd = sBuiltinCmds[Random(NELEMS(sBuiltinCmds))];
    } else if (choice == 7 && FIRST_TABLE_CMD + count < 0xee) {
        cmd = FIRST_TABLE_CMD + count + Random(0xee - FIRST_TABLE_CMD - count); // not in the table
    }

    int others = CommLocal_MaxMachines(CommManager_GetCommType());
    // A client hears only from the host.
    int netId = CommSys_CurNetId() != 0 || others < 1 ? 0 : 1 + (int)Random(others);
    BOOL isKnown = cmd < FIRST_TABLE_CMD + count;
    int header = isKnown && CommCmd_PacketSizeOf(cmd) == PACKET_SIZE_VARIABLE ? 3 : 1;
    int size = isKnown ? PickPayload(cmd, packet + header) : 0;

    packet[0] = cmd;

    if (header == 3) {
        packet[1] = size >> 8;
        packet[2] = size;
    }

    sTotal++;
    Log(netId, cmd, packet + header, size);
    size += header;

    if (sLateFrames == 0 && size > 40 && Random(100) < 10) {
        int half = header + Random(size - header);
        fprintf(stderr, "[link-fuzz] %d bytes now, the rest later\n", half);
        sLateNetId = netId;
        sLateCmd = cmd;
        sLateSize = size - half;
        sLateFrames = 1 + Random(200);
        memcpy(sLate, packet + half, sLateSize);
        Send(1, netId, packet, half, TRUE);
    } else {
        Send(0, netId, packet, size, TRUE);
    }
}

void LinkFuzz_Frame(void)
{
    if (sPerFrame == 0 || !CommSys_IsInitialized() || CommCmd_TableSize() == 0) {
        sLateFrames = 0;
        return;
    }

    if (sLateFrames > 0 && --sLateFrames == 0) {
        fprintf(stderr, "[link-fuzz] rest of cmd %d\n", sLateCmd);
        Send(1, sLateNetId, sLate, sLateSize, FALSE);
    }

    for (int i = 0; i < sPerFrame; i++) {
        SendOne();
    }
}

// Called when the game wants to end the session. TRUE keeps it going if a single packet was the reason, so that a run
// gets further.
BOOL LinkFuzz_ErrorScreen(const char *reason)
{
    if (sSending && strcmp(reason, "communication error") == 0) {
        return FALSE; // only rejects the packet
    }

    fprintf(stderr, "[link-fuzz] error screen: %s, last command %d\n", reason, sLastCommand);
#ifdef __SANITIZE_ADDRESS__
    __sanitizer_print_stack_trace();
#endif
    return sSending;
}

void LinkFuzz_Snapshot(FILE *file)
{
    fprintf(file, ",\"link\":{\"commands\":%d,\"net_id\":%d,\"sent\":%u,\"rejected\":%u}", CommCmd_TableSize(),
        CommSys_IsInitialized() ? CommSys_CurNetId() : -1, sTotal, sTotalRejected);
}
