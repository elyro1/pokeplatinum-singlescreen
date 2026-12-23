#ifndef POKEPLATINUM_TEXTURE_RESOURCE_MANAGER_H
#define POKEPLATINUM_TEXTURE_RESOURCE_MANAGER_H

#include <nnsys.h>
#include "constants/heap.h"

typedef struct FieldTextureManager_t FieldTextureManager;

FieldTextureManager *TextureResourceManager_Create(void);
int TextureResourceManager_LoadTexture(FieldTextureManager *textureManager, NNSG3dResTex *textureResource);
void TextureResourceManager_Free(FieldTextureManager *textureManager);
void TextureResourceManager_FreeSlot(FieldTextureManager *textureManager, int slotIndex);
void TextureResourceManager_FreeAllSlots(FieldTextureManager *textureManager);
void TextureResourceManager_Destroy(FieldTextureManager *textureManager);

#if defined(SDK_BUILD_LINUX) || defined(SDK_BUILD_WIN64)
FieldTextureManager *TextureResourceManager_CreateOnHeap(enum HeapID heapID);
// How many steps into its loop a texture's animation is, with the fraction of
// the current one, or -1 if this area does not have it.
float TextureResourceManager_GetAnimationStep(const FieldTextureManager *textureManager, const char *name);
#endif

#endif // POKEPLATINUM_TEXTURE_RESOURCE_MANAGER_H
