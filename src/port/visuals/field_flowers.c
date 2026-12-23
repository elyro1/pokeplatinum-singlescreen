#include "port/visuals/field_flowers.h"

#include <math.h>
#include <nitro.h>
#include <nnsys.h>
#include <stdlib.h>
#include <string.h>

#include "constants/narc.h"
#include "generated/map_headers.h"

#include "field/field_system.h"

#include "map_matrix.h"
#include "narc.h"

// The town has two chunks of land and the meadow four.
#define CHUNK_LIMIT 8
#define CHUNK_TILES 32

typedef struct {
    int land; // Land data ID plus one; 0 for an unused entry.
    u8 flowers[CHUNK_TILES][CHUNK_TILES];
} FlowerChunk;

static FlowerChunk sChunks[CHUNK_LIMIT];
static int sNextChunk;

typedef struct {
    float x, z;
} FlowerPoint;

static u32 Read32(const u8 *data)
{
    return data[0] | data[1] << 8 | data[2] << 16 | (u32)data[3] << 24;
}

static enum FieldFlower MaterialFlower(const char *name)
{
    // The letter names the color: t3_fl_r_lm18. "g" is the leaves below.
    if (strncmp(name, "t3_fl_", 6) != 0) {
        return FIELD_FLOWER_NONE;
    }
    switch (name[6]) {
    case 'r':
        return FIELD_FLOWER_RED;
    case 'b':
        return FIELD_FLOWER_BLUE;
    case 'p':
        return FIELD_FLOWER_PURPLE;
    case 'y':
        return FIELD_FLOWER_YELLOW;
    default:
        return FIELD_FLOWER_NONE;
    }
}

static float Side(FlowerPoint a, FlowerPoint b, float x, float z)
{
    return (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x);
}

// Marks the tiles whose flowers lie in a triangle. Points are in tiles.
static void FillTriangle(FlowerChunk *chunk, const FlowerPoint points[3], enum FieldFlower flower)
{
    float left = CHUNK_TILES, right = 0, top = CHUNK_TILES, bottom = 0;
    for (int i = 0; i < 3; i++) {
        left = fminf(left, points[i].x);
        right = fmaxf(right, points[i].x);
        top = fminf(top, points[i].z);
        bottom = fmaxf(bottom, points[i].z);
    }
    for (int z = top < 0 ? 0 : (int)top; z < CHUNK_TILES && z < bottom; z++) {
        for (int x = left < 0 ? 0 : (int)left; x < CHUNK_TILES && x < right; x++) {
            // Just off the middle, which the triangles' long edges cross.
            float centerX = x + 0.5f, centerZ = z + 0.47f;
            float a = Side(points[0], points[1], centerX, centerZ);
            float b = Side(points[1], points[2], centerX, centerZ);
            float c = Side(points[2], points[0], centerX, centerZ);
            if ((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) {
                chunk->flowers[z][x] = flower;
            }
        }
    }
}

static int ParameterCount(u8 command)
{
    switch (command) {
    case G3OP_MTX_MODE:
    case G3OP_MTX_POP:
    case G3OP_MTX_STORE:
    case G3OP_MTX_RESTORE:
    case G3OP_COLOR:
    case G3OP_NORMAL:
    case G3OP_TEXCOORD:
    case G3OP_VTX_10:
    case G3OP_VTX_XY:
    case G3OP_VTX_XZ:
    case G3OP_VTX_YZ:
    case G3OP_VTX_DIFF:
    case G3OP_POLYGON_ATTR:
    case G3OP_TEXIMAGE_PARAM:
    case G3OP_TEXPLTT_BASE:
    case G3OP_DIF_AMB:
    case G3OP_SPE_EMI:
    case G3OP_LIGHT_VECTOR:
    case G3OP_LIGHT_COLOR:
    case G3OP_BEGIN:
        return 1;
    case G3OP_VTX_16:
        return 2;
    case G3OP_MTX_SCALE:
    case G3OP_MTX_TRANS:
        return 3;
    case G3OP_NOP:
    case G3OP_MTX_PUSH:
    case G3OP_MTX_IDENTITY:
    case G3OP_END:
        return 0;
    default:
        return -1; // Not found in land models.
    }
}

static int Signed10(u32 value)
{
    return (int)((value & 0x3ff) ^ 0x200) - 0x200;
}

// Walks a shape's display list for the ground its polygons cover.
static void ReadShape(FlowerChunk *chunk, const u8 *list, u32 size, fx32 posScale, enum FieldFlower flower)
{
    const float scale = posScale / (float)FX32_ONE / FX32_ONE / 16;
    int position[3] = { 0, 0, 0 }, primitive = 0, count = 0;
    FlowerPoint points[4];
    for (u32 offset = 0; offset + 4 <= size;) {
        const u8 *commands = list + offset;
        offset += 4;
        for (int i = 0; i < 4; i++) {
            int parameters = ParameterCount(commands[i]);
            if (parameters < 0 || offset + parameters * 4 > size) {
                return;
            }
            u32 a = parameters > 0 ? Read32(list + offset) : 0;
            u32 b = parameters > 1 ? Read32(list + offset + 4) : 0;
            offset += parameters * 4;
            switch (commands[i]) {
            case G3OP_BEGIN:
                primitive = a & 3;
                count = 0;
                continue;
            case G3OP_VTX_16:
                position[0] = (s16)a;
                position[1] = (s16)(a >> 16);
                position[2] = (s16)b;
                break;
            case G3OP_VTX_10:
                position[0] = Signed10(a) * 64;
                position[1] = Signed10(a >> 10) * 64;
                position[2] = Signed10(a >> 20) * 64;
                break;
            case G3OP_VTX_XY:
                position[0] = (s16)a;
                position[1] = (s16)(a >> 16);
                break;
            case G3OP_VTX_XZ:
                position[0] = (s16)a;
                position[2] = (s16)(a >> 16);
                break;
            case G3OP_VTX_YZ:
                position[1] = (s16)a;
                position[2] = (s16)(a >> 16);
                break;
            case G3OP_VTX_DIFF:
                position[0] += Signed10(a);
                position[1] += Signed10(a >> 10);
                position[2] += Signed10(a >> 20);
                break;
            default:
                continue;
            }
            // Models are centered on their chunk.
            FlowerPoint point = {
                position[0] * scale + CHUNK_TILES / 2,
                position[2] * scale + CHUNK_TILES / 2 - FIELD_FLOWER_SOUTH / 16.0f,
            };
            if (primitive == GX_BEGIN_TRIANGLES || primitive == GX_BEGIN_QUADS) {
                int corners = primitive == GX_BEGIN_TRIANGLES ? 3 : 4;
                points[count++] = point;
                if (count == corners) {
                    FillTriangle(chunk, points, flower);
                    if (corners == 4) {
                        points[1] = points[0];
                        FillTriangle(chunk, points + 1, flower);
                    }
                    count = 0;
                }
                continue;
            }
            // In either strip, any three successive points span a triangle.
            points[0] = points[1];
            points[1] = points[2];
            points[2] = point;
            if (++count >= 3) {
                FillTriangle(chunk, points, flower);
            }
        }
    }
}

static void ReadModel(FlowerChunk *chunk, const NNSG3dResMdl *model)
{
    const NNSG3dResMat *materials = NNS_G3dGetMat(model);
    const NNSG3dResShp *shapes = NNS_G3dGetShp(model);
    const u8 *sbc = NNS_G3dGetSbc(model), *end = (const u8 *)materials;
    enum FieldFlower flower = FIELD_FLOWER_NONE;
    while (sbc < end) {
        u8 command = *sbc & NNS_G3D_SBCCMD_MASK, flags = *sbc & NNS_G3D_SBCFLG_MASK;
        switch (command) {
        case NNS_G3D_SBC_NOP:
        case NNS_G3D_SBC_POSSCALE:
            sbc += 1;
            break;
        case NNS_G3D_SBC_NODE:
            sbc += 3;
            break;
        case NNS_G3D_SBC_MTX:
            sbc += 2;
            break;
        case NNS_G3D_SBC_MAT:
            flower = sbc[1] < model->info.numMat ? MaterialFlower(NNS_G3dGetMatNameByIdx(materials, sbc[1])->name) : FIELD_FLOWER_NONE;
            sbc += 2;
            break;
        case NNS_G3D_SBC_SHP:
            if (flower != FIELD_FLOWER_NONE && sbc[1] < model->info.numShp) {
                const NNSG3dResShpData *shape = NNS_G3dGetShpDataByIdx(shapes, sbc[1]);
                ReadShape(chunk, NNS_G3dGetShpDLPtr(shape), NNS_G3dGetShpDLSize(shape), model->info.posScale, flower);
            }
            sbc += 2;
            break;
        case NNS_G3D_SBC_NODEDESC:
            sbc += 4 + !!(flags & NNS_G3D_SBCFLG_001) + !!(flags & NNS_G3D_SBCFLG_010);
            break;
        default:
            return; // The end, or something land models do not use.
        }
    }
}

static const FlowerChunk *GetChunk(int land)
{
    for (int i = 0; i < CHUNK_LIMIT; i++) {
        if (sChunks[i].land == land + 1) {
            return &sChunks[i];
        }
    }
    FlowerChunk *chunk = &sChunks[sNextChunk];
    sNextChunk = (sNextChunk + 1) % CHUNK_LIMIT;
    memset(chunk, 0, sizeof(*chunk));
    chunk->land = land + 1;

    // The file as it is stored, since the loaded models come and go as the
    // player moves: a header with four sizes, the collision, the props and
    // then the model.
    const enum NarcID narc = NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA;
    u32 size = NARC_GetMemberSizeByIndexPair(narc, land);
    u8 *file = size > 16 ? malloc(size) : NULL;
    if (file) {
        NARC_ReadWholeMemberByIndexPair(file, narc, land);
        u32 collision = Read32(file), props = Read32(file + 4), modelSize = Read32(file + 8);
        if (collision < size && props < size && modelSize >= sizeof(NNSG3dResFileHeader) && modelSize < size
            && 16 + collision + props + modelSize <= size) {
            const NNSG3dResFileHeader *header = (const NNSG3dResFileHeader *)(file + 16 + collision + props);
            ReadModel(chunk, NNS_G3dGetMdlByIdx(NNS_G3dGetMdlSet(header), 0));
        }
        free(file);
    }
    return chunk;
}

enum FieldFlower FieldFlowers_AtTile(const FieldSystem *field, int tileX, int tileZ)
{
    int width = MapMatrix_GetWidth(field->mapMatrix), height = MapMatrix_GetHeight(field->mapMatrix);
    if (tileX < 0 || tileZ < 0 || tileX >= width * CHUNK_TILES || tileZ >= height * CHUNK_TILES) {
        return FIELD_FLOWER_NONE;
    }
    int index = tileX / CHUNK_TILES + tileZ / CHUNK_TILES * width;
    int map = MapMatrix_GetMapHeaderIDAtIndex(field->mapMatrix, index);
    if (map != MAP_HEADER_FLOAROMA_TOWN && map != MAP_HEADER_FLOAROMA_MEADOW) {
        return FIELD_FLOWER_NONE;
    }
    const FlowerChunk *chunk = GetChunk(MapMatrix_GetLandDataIDByIndex(index, field->mapMatrix));
    return chunk->flowers[tileZ % CHUNK_TILES][tileX % CHUNK_TILES];
}
