#ifndef POKEPLATINUM_FIELD_TUMBLING_H
#define POKEPLATINUM_FIELD_TUMBLING_H

#include "field_world_particles.h"

// Shared by the leaves and petals that tumble through the air: small pieces
// of battle art, drawn texel by texel so they can turn in any direction.

#define TUMBLE_MAX_WIDTH  5
#define TUMBLE_MAX_HEIGHT 9
#define TUMBLE_MAX_SHRINK 7
#define TUMBLE_TEXTURE    32 // Width and height of the battle art.

typedef struct {
    int width, height;
    // Brightness of each texel, 1 for the brightest; 0 where there is none.
    float tones[TUMBLE_MAX_HEIGHT][TUMBLE_MAX_WIDTH];
} TumbleShape;

typedef struct {
    Vec3 position, along, across, normal;
    float opacity, height;
} TumblePose;

static inline u32 Read32(const u8 *data, u32 offset)
{
    return data[offset] | data[offset + 1] << 8 | data[offset + 2] << 16 | (u32)data[offset + 3] << 24;
}

// Finds a 32x32 A3I5 texture in an SPA file. NULL if there is none.
static inline const u8 *SpaTexture(const u8 *spa, u32 size, int index, const u8 **palette, u32 *colors)
{
    u32 offset = size >= 0x20 ? Read32(spa, 0x18) : size;
    for (; offset < size && size - offset >= 32; index--) {
        u32 room = size - offset, next = Read32(spa, offset + 28);
        if (index > 0) {
            if (next < 32 || next > room) {
                return NULL;
            }
            offset += next;
            continue;
        }
        u32 param = Read32(spa, offset + 4), start = Read32(spa, offset + 12), length = Read32(spa, offset + 16);
        if ((param & 0xfff) != (GX_TEXFMT_A3I5 | 2 << 4 | 2 << 8) || room < 32 + TUMBLE_TEXTURE * TUMBLE_TEXTURE
            || start > room || length > room - start) {
            return NULL;
        }
        *palette = spa + offset + start;
        *colors = length / 2;
        return spa + offset + 32;
    }
    return NULL;
}

// Shrinks such a texture from the given corner. A texel takes the source tone
// closest to its block's average rather than the average itself, which keeps
// the outline crisp. The green channel serves as brightness, and no texel gets
// darker than the darkest.
static inline void ShrinkTexture(const u8 *texels, const u8 *palette, u32 colors, int left, int top, int factor, float darkest, TumbleShape *shape)
{
    GF_ASSERT(factor <= TUMBLE_MAX_SHRINK && shape->width <= TUMBLE_MAX_WIDTH && shape->height <= TUMBLE_MAX_HEIGHT);
    float brightest = 1;
    for (int y = 0; y < shape->height; y++) {
        for (int x = 0; x < shape->width; x++) {
            float tones[TUMBLE_MAX_SHRINK * TUMBLE_MAX_SHRINK], sum = 0;
            int covered = 0;
            for (int i = 0; i < factor * factor; i++) {
                int sourceX = left + x * factor + i % factor, sourceY = top + y * factor + i / factor;
                if (sourceX >= TUMBLE_TEXTURE || sourceY >= TUMBLE_TEXTURE) {
                    continue;
                }
                u8 texel = texels[sourceY * TUMBLE_TEXTURE + sourceX];
                u32 entry = texel & 31;
                if ((texel >> 5) < 2 || entry >= colors) {
                    continue;
                }
                float tone = ((palette[entry * 2] | palette[entry * 2 + 1] << 8) >> 5) & 31;
                tones[covered++] = tone;
                sum += tone;
            }
            shape->tones[y][x] = 0;
            if (covered * 2 < factor * factor) {
                continue;
            }
            float best = tones[0];
            for (int i = 1; i < covered; i++) {
                if (fabsf(tones[i] - sum / covered) < fabsf(best - sum / covered)) {
                    best = tones[i];
                }
            }
            shape->tones[y][x] = fmaxf(best, darkest);
            brightest = fmaxf(brightest, best);
        }
    }
    for (int y = 0; y < shape->height; y++) {
        for (int x = 0; x < shape->width; x++) {
            shape->tones[y][x] /= brightest;
        }
    }
}

// Gust fronts roll across the land the way the clouds and the weather drift,
// towards -x, with calmer spells in between.
static inline float Gust(float x, float z, float time)
{
    float front = sinf(0.021f * x + 0.011f * z + 0.95f * time);
    float spell = sinf(0.0047f * x - 0.006f * z + 0.23f * time + 1.3f);
    return Smooth(-0.1f, 1, front) * (0.62f + 0.38f * spell);
}

// Whether something coming down here would settle on open ground.
static inline BOOL LandingHeight(FieldSystem *field, float x, float z, float hint, float *height)
{
    int tileX = (int)floorf(x / 16), tileZ = (int)floorf(z / 16);
    return GroundHeight(field, x, z, hint, height) && !TerrainCollisionManager_CheckCollision(field, tileX, tileZ)
        && !TileBehavior_IsSurfable(TileBehavior(field, tileX, tileZ));
}

static inline void OrientTumble(TumblePose *pose, float yaw, float pitch, float roll)
{
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch), cr = cosf(roll), sr = sinf(roll);
    Vec3 up = { -cy * sp, cp, -sy * sp };
    pose->along = (Vec3) { cy * cp, sp, sy * cp };
    pose->across = (Vec3) { -sy * cr + up.x * sr, up.y * sr, cy * cr + up.z * sr };
    pose->normal = (Vec3) { up.x * cr + sy * sr, up.y * cr, up.z * cr - cy * sr };
}

static inline float Dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Edge-on, a shape thins out to a broken line. Hold it a little open to the
// camera; the turn passes too fast to notice.
static inline void KeepOpen(TumblePose *pose, Vec3 view)
{
    const float least = 0.5f;
    float facing = Dot(pose->normal, view);
    if (fabsf(facing) >= least) {
        return;
    }
    float push = (facing < 0 ? -least : least) - facing;
    Vec3 n = { pose->normal.x + push * view.x, pose->normal.y + push * view.y, pose->normal.z + push * view.z };
    float length = sqrtf(Dot(n, n));
    n = (Vec3) { n.x / length, n.y / length, n.z / length };
    Vec3 along = pose->along;
    float lean = Dot(along, n);
    along = (Vec3) { along.x - lean * n.x, along.y - lean * n.y, along.z - lean * n.z };
    length = sqrtf(Dot(along, along));
    along = (Vec3) { along.x / length, along.y / length, along.z / length };
    pose->normal = n;
    pose->along = along;
    pose->across = (Vec3) { along.y * n.z - along.z * n.y, along.z * n.x - along.x * n.z, along.x * n.y - along.y * n.x };
}

// Size is 1 for a leaf.
static inline void DrawTumbleShadow(const TumblePose *pose, const Vec3 *origin, float ground, float size, int id)
{
    // Wider and fainter the higher it flies.
    float radius = size * (2.2f + 0.05f * pose->height);
    SIM_SetFieldEffect(1, size * pose->opacity * 0.42f / (1 + 0.035f * pose->height));
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 30, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(GX_RGB(0, 3, 2));
    G3_Begin(GX_BEGIN_QUADS);
    WorldQuad(origin, (Vec3) { pose->position.x, ground + 0.2f, pose->position.z }, (Vec3) { radius, 0, 0 }, (Vec3) { 0, 0, radius });
    G3_End();
}

static inline int Shade(float value)
{
    return value > 31 ? 31 : (int)(value + 0.5f);
}

static inline void BeginTumbleTexels(const TumblePose *pose, int id)
{
    SIM_SetFieldEffect(0, 0);
    int alpha = (int)(pose->opacity * 31 + 0.5f);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, alpha < 1 ? 1 : alpha, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
}

static inline void DrawTumbleTexel(const TumblePose *pose, const TumbleShape *shape, const Vec3 *origin, int x, int y)
{
    const int corners[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    for (int i = 0; i < 4; i++) {
        float across = x + corners[i][0] - shape->width * 0.5f, along = y + corners[i][1] - shape->height * 0.5f;
        WorldVertex(origin, pose->position.x + across * pose->across.x + along * pose->along.x, pose->position.y + across * pose->across.y + along * pose->along.y, pose->position.z + across * pose->across.z + along * pose->along.z);
    }
}

#endif
