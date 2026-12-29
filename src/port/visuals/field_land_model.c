#include "port/visuals/field_land_model.h"

#include <math.h>
#include <nitro.h>
#include <nnsys.h>
#include <stdlib.h>
#include <string.h>

#include "constants/narc.h"

#include "port/gameplay/wild_terrain.h"

#include "narc.h"

static u32 Read32(const u8 *data)
{
    return data[0] | data[1] << 8 | data[2] << 16 | (u32)data[3] << 24;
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

static BOOL DecodeVertex(u8 command, u32 a, u32 b, int position[3])
{
    switch (command) {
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
        return FALSE;
    }
    return TRUE;
}

// Walks a shape's display list.
static void ReadShape(const u8 *list, u32 size, fx32 posScale, float origin, const char *material, FieldLandVisitor visit, void *user)
{
    const float scale = posScale / (float)FX32_ONE / FX32_ONE;
    int position[3] = { 0, 0, 0 }, primitive = 0, count = 0;
    float u = 0, v = 0;
    FieldLandPoint points[4];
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
            case G3OP_TEXCOORD:
                u = (s16)a / 16.0f;
                v = (s16)(a >> 16) / 16.0f;
                continue;
            default:
                if (!DecodeVertex(commands[i], a, b, position)) {
                    continue;
                }
            }
            FieldLandPoint point = { position[0] * scale + origin, position[1] * scale, position[2] * scale + origin, u, v };
            if (primitive == GX_BEGIN_TRIANGLES || primitive == GX_BEGIN_QUADS) {
                int corners = primitive == GX_BEGIN_TRIANGLES ? 3 : 4;
                points[count++] = point;
                if (count == corners) {
                    visit(user, material, points);
                    if (corners == 4) {
                        points[1] = points[0];
                        visit(user, material, points + 1);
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
                visit(user, material, points);
            }
        }
    }
}

static void ReadModel(const NNSG3dResMdl *model, float origin, FieldLandVisitor visit, void *user)
{
    const NNSG3dResMat *materials = NNS_G3dGetMat(model);
    const NNSG3dResShp *shapes = NNS_G3dGetShp(model);
    const u8 *sbc = NNS_G3dGetSbc(model), *end = (const u8 *)materials;
    char material[17] = "";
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
            material[0] = '\0';
            if (sbc[1] < model->info.numMat) {
                memcpy(material, NNS_G3dGetMatNameByIdx(materials, sbc[1])->name, 16);
            }
            sbc += 2;
            break;
        case NNS_G3D_SBC_SHP:
            if (sbc[1] < model->info.numShp) {
                const NNSG3dResShpData *shape = NNS_G3dGetShpDataByIdx(shapes, sbc[1]);
                ReadShape(NNS_G3dGetShpDLPtr(shape), NNS_G3dGetShpDLSize(shape), model->info.posScale, origin, material, visit, user);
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

void FieldLandModel_Visit(int land, FieldLandVisitor visit, void *user)
{
    // The file as it is stored, since the loaded models come and go as the
    // player moves: a header with four sizes, the collision, the props and
    // then the model.
    const enum NarcID narc = NARC_INDEX_FIELDDATA__LAND_DATA__LAND_DATA;
    u32 size = NARC_GetMemberSizeByIndexPair(narc, land);
    u8 *file = size > 16 ? malloc(size) : NULL;
    if (!file) {
        return;
    }
    NARC_ReadWholeMemberByIndexPair(file, narc, land);
    u32 collision = Read32(file), props = Read32(file + 4), modelSize = Read32(file + 8);
    if (collision < size && props < size && modelSize >= sizeof(NNSG3dResFileHeader) && modelSize < size
        && 16 + collision + props + modelSize <= size) {
        const NNSG3dResFileHeader *header = (const NNSG3dResFileHeader *)(file + 16 + collision + props);
        // Models are centered on their chunk.
        ReadModel(NNS_G3dGetMdlByIdx(NNS_G3dGetMdlSet(header), 0), 256, visit, user);
    }
    free(file);
}

void FieldLandModel_VisitProp(const NNSG3dResMdl *model, FieldLandVisitor visit, void *user)
{
    ReadModel(model, 0, visit, user);
}

// Trees in the same row can share one shape. Expand relative vertices in a
// temporary display list so moving one crown doesn't move the rest of the map.
void FieldLandModel_ShakeTree(NNSG3dRS *state, const VecFx32 *tree, float shift)
{
    const NNSG3dResMdl *model = state->pRenderObj->resMdl;
    if (state->currentMat >= model->info.numMat || state->c[1] >= model->info.numShp) {
        return;
    }
    const NNSG3dResName *name = NNS_G3dGetMatNameByIdx(NNS_G3dGetMat(model), state->currentMat);
    if (!WildTerrain_IsTreeMaterial(name->name) || model->info.posScale <= 0) {
        return;
    }
    const NNSG3dResShpData *shape = NNS_G3dGetShpDataByIdx(state->pResShp, state->c[1]);
    const u8 *list = NNS_G3dGetShpDLPtr(shape);
    u32 size = NNS_G3dGetShpDLSize(shape);
    const VecFx32 *base = NNS_G3dGlbGetBaseTrans();
    float x = (tree->x - base->x) / (float)FX32_ONE;
    float y = (tree->y - base->y) / (float)FX32_ONE;
    float z = (tree->z - base->z) / (float)FX32_ONE;
    float scale = model->info.posScale / (float)FX32_ONE / FX32_ONE;
    u32 *copy = malloc((size_t)size * 2);
    if (!copy) {
        return;
    }
    int position[3] = { 0 };
    u32 count = 0;
    BOOL changed = FALSE;
    for (u32 offset = 0; offset + 4 <= size;) {
        const u8 *commands = list + offset;
        offset += 4;
        u32 group = count++;
        copy[group] = 0;
        for (int i = 0; i < 4; i++) {
            u8 command = commands[i];
            int parameters = ParameterCount(command);
            if (parameters < 0 || offset + parameters * 4 > size) {
                free(copy);
                return;
            }
            u32 a = parameters ? Read32(list + offset) : 0;
            u32 b = parameters > 1 ? Read32(list + offset + 4) : 0;
            if (DecodeVertex(command, a, b, position)) {
                float dx = position[0] * scale - x, dz = position[2] * scale - z;
                float height = fminf(1, fmaxf(0, (position[1] * scale - y) / 30));
                float weight = fmaxf(0, 1 - (dx * dx + dz * dz) / (29 * 29));
                int delta = (int)roundf(shift * height * weight / scale);
                // At a chunk boundary, keep the vertex in the signed VTX_16 range.
                if (position[0] + delta < -32768 || position[0] + delta > 32767) {
                    delta = 0;
                }
                changed |= delta != 0;
                command = G3OP_VTX_16;
                copy[count++] = (u16)(position[0] + delta) | ((u32)(u16)position[1] << 16);
                copy[count++] = (u16)position[2];
            } else {
                memcpy(copy + count, list + offset, parameters * 4);
                count += parameters;
            }
            copy[group] |= (u32)command << (8 * i);
            offset += parameters * 4;
        }
    }
    if (changed) {
        NNS_G3dRSSetFlag(state, NNS_G3D_RSFLAG_SKIP);
        NNS_G3dGeBufferOP_N(copy[0], copy + 1, count - 1);
    }
    free(copy);
}
