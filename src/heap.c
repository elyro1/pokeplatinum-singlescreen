#include "heap.h"

#include <nitro.h>
#include <string.h>
#if defined(SDK_BUILD_LINUX) || defined(SDK_BUILD_WIN64)
#include <stdlib.h>
#endif

#include "comm_manager.h"
#include "error_message_reset.h"

typedef struct HeapInfo {
    NNSFndHeapHandle *heapHandles;
    NNSFndHeapHandle *parentHeapHandles;
    void **subHeapRawPtrs;
    u16 *numMemBlocks;
    u8 *heapIdxs;
    u16 totalNumHeaps;
    u16 nTemplates;
    u16 maxHeaps;
    u16 unallocatedHeapID;
} HeapInfo;

typedef struct MemoryBlock {
    u8 filler_00[12];
    u32 heapID : 8;
    u32 filler_0D : 24;
} MemoryBlock;

static HeapInfo sHeapInfo;

#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/asan_interface.h>
#include <stddef.h>

// ASan sees a DS heap as one big buffer. With PLATINUM_ASAN_HEAP=1, blocks handed to the game come from malloc
// instead. The DS heap still reserves the same space, to run full at the same point.
typedef struct AsanBlock {
    struct AsanBlock *prev, *next;
    void *reserved;
    u8 heapIndex;
    _Alignas(16) MemoryBlock header; // Must stay right before the data
} AsanBlock;

#define ASAN_BLOCK(ptr) ((AsanBlock *)((u8 *)(ptr) - offsetof(AsanBlock, header)))

static AsanBlock *sAsanBlocks;
static BOOL sUseAsanBlocks;

static void *AsanBlock_New(void *reserved, u32 size, u8 heapIndex)
{
    if (!sUseAsanBlocks) {
        return reserved;
    }

    AsanBlock *block = malloc(offsetof(AsanBlock, header) + size);

    block->prev = NULL;
    block->next = sAsanBlocks;
    block->reserved = reserved;
    block->heapIndex = heapIndex;

    if (sAsanBlocks) {
        sAsanBlocks->prev = block;
    }

    sAsanBlocks = block;
    // What the DS heap holds there: code that forgets to clear a block sees the same leftovers.
    memcpy(&block->header, reserved, size);
    return &block->header;
}

static void *AsanBlock_Release(void *ptr)
{
    if (!sUseAsanBlocks) {
        return ptr;
    }

    AsanBlock *block = ASAN_BLOCK(ptr);
    void *reserved = block->reserved;

    if (block->prev) {
        block->prev->next = block->next;
    } else {
        sAsanBlocks = block->next;
    }

    if (block->next) {
        block->next->prev = block->prev;
    }

    free(block);
    return reserved;
}

// Destroying a heap frees its blocks.
static void AsanBlock_ReleaseHeap(u8 heapIndex)
{
    for (AsanBlock *block = sAsanBlocks, *next; block; block = next) {
        next = block->next;

        if (block->heapIndex == heapIndex) {
            AsanBlock_Release(&block->header);
        }
    }
}
#endif

static BOOL CreateHeapInternal(enum HeapID parent, enum HeapID child, u32 size, s32 alignment);

void Heap_InitSystem(const HeapParam *templates, u32 nTemplates, u32 totalNumHeaps, u32 preSize)
{
    void *ptr;
    u32 i;
    u32 usableHeaps = nTemplates + 24;

#ifdef __SANITIZE_ADDRESS__
    sUseAsanBlocks = getenv("PLATINUM_ASAN_HEAP") != NULL;
#endif

    if (totalNumHeaps < usableHeaps) {
        totalNumHeaps = usableHeaps;
    }

    if (preSize != 0) {
        // force align
        while (preSize % 4 != 0) {
            preSize++;
        }
        OS_AllocFromMainArenaLo(preSize, 4);
    }

    sHeapInfo.heapHandles = OS_AllocFromMainArenaLo(
        (usableHeaps + 1) * sizeof(NNSFndHeapHandle)
            + usableHeaps * sizeof(NNSFndHeapHandle)
            + usableHeaps * sizeof(void *)
            + totalNumHeaps * sizeof(u16)
            + totalNumHeaps,
        4);
    sHeapInfo.parentHeapHandles = sHeapInfo.heapHandles + (usableHeaps + 1);
    sHeapInfo.subHeapRawPtrs = (void **)(sHeapInfo.parentHeapHandles + usableHeaps);
    sHeapInfo.numMemBlocks = (u16 *)(sHeapInfo.subHeapRawPtrs + usableHeaps);
    sHeapInfo.heapIdxs = (u8 *)(sHeapInfo.numMemBlocks + totalNumHeaps);
    sHeapInfo.totalNumHeaps = (u16)totalNumHeaps;
    sHeapInfo.nTemplates = (u16)nTemplates;
    sHeapInfo.unallocatedHeapID = (u16)usableHeaps;
    sHeapInfo.maxHeaps = (u16)usableHeaps;

    for (i = 0; i < nTemplates; i++) {
        switch (templates[i].arena) {
        case OS_ARENA_MAIN:
        default:
            ptr = OS_AllocFromMainArenaLo(templates[i].size, 4);
            break;
        case OS_ARENA_MAINEX:
            ptr = OS_AllocFromMainExArenaHi(templates[i].size, 4);
            break;
        }

        if (ptr != NULL) {
            sHeapInfo.heapHandles[i] = NNS_FndCreateExpHeap(ptr, templates[i].size);
            sHeapInfo.heapIdxs[i] = (u8)i;
        } else {
            GF_ASSERT(FALSE);
        }
    }

    for (i = nTemplates; i < usableHeaps + 1; i++) {
        sHeapInfo.heapHandles[i] = NNS_FND_HEAP_INVALID_HANDLE;
        sHeapInfo.heapIdxs[i] = (u8)sHeapInfo.unallocatedHeapID;
    }

    while (i < totalNumHeaps) {
        sHeapInfo.heapIdxs[i++] = (u8)sHeapInfo.unallocatedHeapID;
    }

    for (i = 0; i < totalNumHeaps; i++) {
        sHeapInfo.numMemBlocks[i] = 0;
    }
}

static s32 FindFirstAvailableHeapHandle(void)
{
    s32 i;

    for (i = sHeapInfo.nTemplates; i < sHeapInfo.maxHeaps; i++) {
        if (sHeapInfo.heapHandles[i] == NNS_FND_HEAP_INVALID_HANDLE) {
            return i;
        }
    }

    return -1;
}

BOOL Heap_Create(enum HeapID parent, enum HeapID child, u32 size)
{
    return CreateHeapInternal(parent, child, size, 4);
}

BOOL Heap_CreateAtEnd(enum HeapID parent, enum HeapID child, u32 size)
{
    return CreateHeapInternal(parent, child, size, -4);
}

static BOOL CreateHeapInternal(enum HeapID parent, enum HeapID child, u32 size, s32 alignment)
{
    GF_ASSERT(OS_GetProcMode() != OS_PROCMODE_IRQ);

    u8 *ptr = sHeapInfo.heapIdxs;
    if (sHeapInfo.unallocatedHeapID == ptr[child]) {
        NNSFndHeapHandle parentHeap = sHeapInfo.heapHandles[ptr[parent]];
        if (parentHeap != NNS_FND_HEAP_INVALID_HANDLE) {
            BOOL nativeScenery = FALSE;
#if defined(SDK_BUILD_LINUX) || defined(SDK_BUILD_WIN64)
            nativeScenery = child == HEAP_ID_FIELD_SCENERY;
#endif
            // Additional visible areas must not consume the DS gameplay heap.
            void *newHeapAddr;
#if defined(SDK_BUILD_LINUX) || defined(SDK_BUILD_WIN64)
            if (nativeScenery) {
                newHeapAddr = malloc(size);
            } else
#endif
            {
                newHeapAddr = NNS_FndAllocFromExpHeapEx(parentHeap, size, alignment);
            }
            if (newHeapAddr != NULL) {
                s32 i = FindFirstAvailableHeapHandle();
                if (i >= 0) {
                    sHeapInfo.heapHandles[i] = NNS_FndCreateExpHeap(newHeapAddr, size);

                    if (sHeapInfo.heapHandles[i] != NNS_FND_HEAP_INVALID_HANDLE) {
                        sHeapInfo.parentHeapHandles[i] = nativeScenery ? NNS_FND_HEAP_INVALID_HANDLE : parentHeap;
                        sHeapInfo.subHeapRawPtrs[i] = newHeapAddr;
                        sHeapInfo.heapIdxs[child] = (u8)i;

                        return TRUE;
                    } else {
                        GF_ASSERT(FALSE);
                    }
                } else {
                    GF_ASSERT(FALSE);
                }
#if defined(SDK_BUILD_LINUX) || defined(SDK_BUILD_WIN64)
                if (nativeScenery) {
                    free(newHeapAddr);
                }
#endif
            } else {
                GF_ASSERT(FALSE);
            }
        } else {
            GF_ASSERT(FALSE);
        }
    } else {
        GF_ASSERT(FALSE);
    }
    return FALSE;
}

void Heap_Destroy(enum HeapID heapID)
{
    GF_ASSERT(OS_GetProcMode() != OS_PROCMODE_IRQ);

    NNSFndHeapHandle handle = sHeapInfo.heapHandles[sHeapInfo.heapIdxs[heapID]];

    if (handle != NNS_FND_HEAP_INVALID_HANDLE) {
#ifdef __SANITIZE_ADDRESS__
        AsanBlock_ReleaseHeap(sHeapInfo.heapIdxs[heapID]);
#endif
        NNS_FndDestroyExpHeap(handle);

        u8 index = sHeapInfo.heapIdxs[heapID];
        NNSFndHeapHandle parentHeap = sHeapInfo.parentHeapHandles[index];
        void *childRaw = sHeapInfo.subHeapRawPtrs[index];
#if defined(SDK_BUILD_LINUX) || defined(SDK_BUILD_WIN64)
        if (heapID == HEAP_ID_FIELD_SCENERY) {
            free(childRaw);
        } else
#endif
        if (parentHeap != NNS_FND_HEAP_INVALID_HANDLE && childRaw != NULL) {
            NNS_FndFreeToExpHeap(parentHeap, childRaw);
        } else {
            GF_ASSERT(FALSE);
        }

        sHeapInfo.heapHandles[sHeapInfo.heapIdxs[heapID]] = NULL;
        sHeapInfo.parentHeapHandles[sHeapInfo.heapIdxs[heapID]] = NULL;
        sHeapInfo.subHeapRawPtrs[sHeapInfo.heapIdxs[heapID]] = NULL;

        sHeapInfo.heapIdxs[heapID] = (u8)sHeapInfo.unallocatedHeapID;
    }
}

static void *AllocFromHeapInternal(NNSFndHeapHandle heap, u32 size, s32 alignment, enum HeapID heapID)
{
    GF_ASSERT(heap != NNS_FND_HEAP_INVALID_HANDLE);

    OSIntrMode intrMode = OS_DisableInterrupts();
    size += sizeof(MemoryBlock);
    void *ptr = NNS_FndAllocFromExpHeapEx(heap, size, alignment);

    OS_RestoreInterrupts(intrMode);
    if (ptr != NULL) {
#ifdef __SANITIZE_ADDRESS__
        ptr = AsanBlock_New(ptr, size, sHeapInfo.heapIdxs[heapID]);
#endif
        ((MemoryBlock *)ptr)->heapID = heapID;

        ptr += sizeof(MemoryBlock);
    }

    return ptr;
}

static void AllocFail(void)
{
    if (CommManager_IsInitialized()) {
        ErrorMessageReset_PrintErrorAndReset();
    }
}

void *Heap_Alloc(u32 heapID, u32 size)
{
    void *ptr = NULL;

    if ((u32)heapID < sHeapInfo.totalNumHeaps) {
        u8 index = sHeapInfo.heapIdxs[heapID];
        ptr = AllocFromHeapInternal(sHeapInfo.heapHandles[index], size, 4, heapID);
    }

    if (ptr != NULL) {
        sHeapInfo.numMemBlocks[heapID]++;
    } else {
        AllocFail();
    }

    return ptr;
}

void *Heap_AllocAtEnd(u32 heapID, u32 size)
{
    void *ptr = NULL;

    if ((u32)heapID < sHeapInfo.totalNumHeaps) {
        u8 index = sHeapInfo.heapIdxs[heapID];
        ptr = AllocFromHeapInternal(sHeapInfo.heapHandles[index], size, -4, heapID);
    }

    if (ptr != NULL) {
        sHeapInfo.numMemBlocks[heapID]++;
    } else {
        AllocFail();
    }

    return ptr;
}

void Heap_Free(void *ptr)
{
    ptr -= sizeof(MemoryBlock);
    enum HeapID heapID = (enum HeapID)((MemoryBlock *)ptr)->heapID;

    if ((u32)heapID < sHeapInfo.totalNumHeaps) {
        u8 index = sHeapInfo.heapIdxs[heapID];
        NNSFndHeapHandle heap = sHeapInfo.heapHandles[index];

        GF_ASSERT(heap != NNS_FND_HEAP_INVALID_HANDLE);

        if (sHeapInfo.numMemBlocks[heapID] == 0) {
            GF_heap_c_dummy_return_true(heapID);
        }

        GF_ASSERT(sHeapInfo.numMemBlocks[heapID] != 0);

        sHeapInfo.numMemBlocks[heapID]--;

        OSIntrMode intrMode = OS_DisableInterrupts();
#ifdef __SANITIZE_ADDRESS__
        ptr = AsanBlock_Release(ptr);
#endif
        NNS_FndFreeToExpHeap(heap, ptr);
        OS_RestoreInterrupts(intrMode);
        return;
    }

    GF_ASSERT(FALSE);
}

void Heap_FreeExplicit(u32 heapID, void *ptr)
{
    GF_ASSERT(OS_GetProcMode() != OS_PROCMODE_IRQ);

    if ((u32)heapID < sHeapInfo.totalNumHeaps) {
        u8 index = sHeapInfo.heapIdxs[heapID];
        NNSFndHeapHandle heap = sHeapInfo.heapHandles[index];

        GF_ASSERT(heap != NNS_FND_HEAP_INVALID_HANDLE);

        ptr -= sizeof(MemoryBlock);
        GF_ASSERT(((MemoryBlock *)ptr)->heapID == heapID);

#ifdef __SANITIZE_ADDRESS__
        ptr = AsanBlock_Release(ptr);
#endif
        NNS_FndFreeToExpHeap(heap, ptr);
        GF_ASSERT(sHeapInfo.numMemBlocks[heapID] != 0);
        sHeapInfo.numMemBlocks[heapID]--;
        return;
    }

    GF_ASSERT(FALSE);
}

u32 HeapExp_FndGetTotalFreeSize(u32 heapID)
{
    if ((u32)heapID < sHeapInfo.totalNumHeaps) {
        u8 index = sHeapInfo.heapIdxs[heapID];
        return NNS_FndGetTotalFreeSizeForExpHeap(sHeapInfo.heapHandles[index]);
    }

    GF_ASSERT(FALSE);
    return 0;
}

// Size and free bytes of a heap that exists, for the test bridge's state snapshot
BOOL Heap_GetUsage(u32 heapID, u32 *size, u32 *freeBytes)
{
    if (heapID >= sHeapInfo.totalNumHeaps) {
        return FALSE;
    }

    u8 index = sHeapInfo.heapIdxs[heapID];
    if (index == sHeapInfo.unallocatedHeapID || sHeapInfo.heapHandles[index] == NNS_FND_HEAP_INVALID_HANDLE) {
        return FALSE;
    }

    NNSFndHeapHandle heap = sHeapInfo.heapHandles[index];
    *size = (u32)((u8 *)NNS_FndGetHeapEndAddress(heap) - (u8 *)NNS_FndGetHeapStartAddress(heap));
    *freeBytes = NNS_FndGetTotalFreeSizeForExpHeap(heap);
    return TRUE;
}

void HeapExp_FndInitAllocator(NNSFndAllocator *pAllocator, u32 heapID, int alignment)
{
    if ((u32)heapID < sHeapInfo.totalNumHeaps) {
        u8 index = sHeapInfo.heapIdxs[heapID];
        NNS_FndInitAllocatorForExpHeap(pAllocator, sHeapInfo.heapHandles[index], alignment);
        return;
    }

    GF_ASSERT(FALSE);
}

void Heap_Realloc(void *ptr, u32 newSize)
{
    GF_ASSERT(OS_GetProcMode() != OS_PROCMODE_IRQ);

    newSize += sizeof(MemoryBlock);
    ptr -= sizeof(MemoryBlock);

#ifdef __SANITIZE_ADDRESS__
    void *data = ptr;

    if (sUseAsanBlocks) {
        ptr = ASAN_BLOCK(ptr)->reserved;
    }
#endif

    if (NNS_FndGetSizeForMBlockExpHeap(ptr) >= newSize) {
#ifdef __SANITIZE_ADDRESS__
        u32 heapID = ((MemoryBlock *)data)->heapID;

        if (sUseAsanBlocks) {
            ASAN_POISON_MEMORY_REGION((u8 *)data + newSize, NNS_FndGetSizeForMBlockExpHeap(ptr) - newSize);
        }

#else
        u32 heapID = ((MemoryBlock *)ptr)->heapID;
#endif
        u8 index = sHeapInfo.heapIdxs[heapID];

        NNS_FndResizeForMBlockExpHeap(sHeapInfo.heapHandles[index], ptr, newSize);
        return;
    }
    GF_ASSERT(FALSE);
}

BOOL GF_heap_c_dummy_return_true(u32 heapID)
{
    return TRUE;
}
