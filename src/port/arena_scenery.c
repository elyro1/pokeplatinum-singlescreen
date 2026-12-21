// Wraparound pixel scenery for BW battles. One RGBA texture contains the
// horizon (bottom 128 rows) and sixteen 64px cutouts for the field above it.
// Draw it once on a change of environment or lighting, never per frame.
#include "port/arena_scenery.h"
#include "port/visuals/field_visuals.h"

#include <math.h>
#include <nitro.h>
#include <simulator/sim.h>
#include <stdlib.h>

enum {
    WIDTH = 3072,
    SUN_COLUMN = 1316,
    DESERT_SUN_COLUMN = 1200,
    SKY = 128,
    TILE = 64,
    CAVE_BAY = WIDTH / ARENA_CAVE_PASSAGES,
    CAVE_OPENING = 1356
};
static u8 *pixels;
static int tile;
static u32 seed;

// BW2 takes its time and weather at battle start. Keep its palette changes
// and use the same twilight as the field for the additional light sources.
ArenaLight ArenaScenery_Light(int seconds, int weather)
{
    ArenaLight light = { .shadowReach = 0.30f, .shadowStrength = 0.40f };
    if (seconds < 0) {
        return light;
    }
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    FieldNightLighting sky;
    FieldVisuals_NightLighting(seconds, &sky);
    float hour = seconds / 3600.0f;
    float lowSun = fmaxf(0, 1 - fabsf(hour - 18) * 0.5f);
    lowSun = lowSun * lowSun * (3 - 2 * lowSun);
    if (config->enhancedDayNight) {
        light.sunset = lowSun * (weather ? 0.25f : 1);
        light.night = sky.emissionActivation;
    }
    // Let the first lamps and fireflies come on before sunset. Once
    // the sun is down the rest follow the field's twilight transition.
    float dusk = (hour < 18 ? lowSun : 1) * sky.sunIntensity;
    light.lamps = config->nightGlows ? sky.emissionActivation + 0.65f * dusk : 0;
    light.fireflies = sky.emissionActivation + 0.35f * dusk;

    // Keep the low sun's cast through sunset. By night only the
    // short shadows remain, as in unlit battles.
    float altitude = sinf(3.14159265f * (hour - 6) / 12);
    float day = fminf(1, fmaxf(0, (altitude + 0.15f) * 4));
    light.shadowReach += (FieldVisuals_SunShadowLength(seconds) - light.shadowReach) * day;
    light.shadowReach += (1.55f - light.shadowReach) * light.sunset;
    light.shadowStrength = 0.32f + 0.16f * fmaxf(day, light.sunset);
    light.shadowSide = 0.78f * sinf((hour - 12) * 3.14159265f / 12) * fmaxf(day, light.sunset);
    return light;
}

// Only the painted atlas uses discrete palette steps.
static int sunset, night, lamps;

ArenaSun ArenaScenery_Sun(int field, float gold)
{
    int column = SUN_COLUMN;
    float radius = ARENA_GROUND_RADIUS;
    float opacity;
    switch (field) {
    case 0:
    case 1:
    case 8:
        // The meadow and sea draw a billboard inside the sky cylinder.
        radius = 57;
        opacity = (gold - 0.25f) / 0.75f;
        break;
    case 2:
    case 3:
    case 6:
    case 7:
    case 10:
    case 16:
        // Match OutdoorSky's palette steps.
        opacity = ((int)(gold * 32 + 0.5f) - 8) / 24.0f;
        break;
    case 9:
        column = DESERT_SUN_COLUMN;
        opacity = 1;
        break;
    default:
        return (ArenaSun){ 0 };
    }
    float angle = (0.25f + (float)column / WIDTH) * 6.2831853f;
    return (ArenaSun){ radius * cosf(angle), radius * sinf(angle), fmaxf(0, opacity) };
}

static int RandomBelow(int n)
{
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) % n;
}

static u32 Mix(u32 a, u32 b, int t, int end)
{
    if (t <= 0) {
        return a;
    }
    if (t >= end) {
        return b;
    }
    u32 color = 0;
    for (int i = 0; i <= 16; i += 8) {
        color |= ((((a >> i) & 255) * (end - t) + ((b >> i) & 255) * t) / end) << i;
    }
    return color;
}

static void Dot(int x, int y, u32 color)
{
    if (tile >= 0) {
        if ((unsigned)x >= TILE || (unsigned)y >= TILE) {
            return;
        }
        x += tile * TILE;
        y += SKY;
    } else {
        if ((unsigned)y >= SKY) {
            return;
        }
        x = (x + WIDTH) % WIDTH;
    }
    u8 *dst = pixels + (y * WIDTH + x) * 4;
    dst[0] = color >> 16;
    dst[1] = color >> 8;
    dst[2] = color;
    dst[3] = 255;
}

static void Box(int x, int y, int w, int h, u32 color)
{
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            Dot(x + i, y + j, color);
        }
    }
}

static void Oval(int x, int y, int rx, int ry, u32 color)
{
    for (int j = -ry; j <= ry; j++) {
        int half = (int)(rx * sqrtf(1.0f - (float)(j * j) / ((ry + 0.25f) * (ry + 0.25f))));
        Box(x - half, y + j, half * 2 + 1, 1, color);
    }
}

static void Gradient(u32 low, u32 high, int height)
{
    for (int y = 0; y < SKY; y++) {
        Box(0, y, WIDTH, 1, Mix(low, high, y, height));
    }
}

static void OutdoorSky(u32 low, u32 high, int height, int sunY)
{
    for (int y = 0; y < SKY; y++) {
        u32 sky = Mix(low, high, y, height);
        u32 dusk = y < 28 ? Mix(0xffed96, 0xffaa62, y, 28) : Mix(0xffaa62, 0x965796, y - 28, 38);
        u32 blue = Mix(0x779bc8, 0x212555, y, height);
        sky = Mix(Mix(sky, dusk, sunset, 32), blue, night, 32);
        Box(0, y, WIDTH, 1, sky);
        if (sunset > 8) {
            // The clouds and silhouettes painted next can hide part of
            // the disc. Use the same angle around the drum in every scene.
            int dy = y - sunY;
            for (int dx = -40; dx <= 40; dx++) {
                int d = dx * dx + dy * dy;
                if (d < 1600) {
                    u32 glow = d <= 100 ? Mix(0xffda73, 0xfffadc, dy + 10, 20)
                                        : Mix(0xffe270, sky, (int)sqrtf(d), 40);
                    Dot(SUN_COLUMN + dx, y, Mix(sky, glow, sunset - 8, 24));
                }
            }
        }
        if (night && y > 24) {
            // Use an independent sequence so time never moves a building or tree.
            for (int i = 0; i < 7; i++) {
                int x = (y * 1093 + i * 427 + i * y * y) % WIDTH;
                Dot(x, y, Mix(sky, 0xc3ebff, night, 36 + i * 9));
            }
        }
    }
}

// Keep the same houses dark each night. A pair of warm shades breaks
// up long runs of identical windows without changing the layout's seed.
static u32 Window(int x, int y, u32 glass)
{
    int room = (x * 7 + y * 13 + x / 11) % 9;
    u32 unlit = Mix(glass, 0x415083, night, 32);
    return room < 2 ? unlit : Mix(unlit, room < 5 ? 0xffbd63 : 0xffed9b, lamps, 32);
}

static void Lamp(int x, int y, int h)
{
    Box(x - 1, y, 3, h, 0x374662);
    Box(x, y + 2, 1, h - 1, 0x7787a0);
    Box(x - 2, y, 5, h / 6, 0x344055);
    Box(x - 3, y + h, 7, 9, 0x33405b);
    Box(x - 2, y + h + 1, 5, 6, Mix(0xb7c7cf, 0xffaf52, lamps, 32));
    Box(x - 1, y + h + 2, 3, 5, Mix(0xecebdc, 0xfff9bf, lamps, 32));
    Box(x - 4, y + h + 8, 9, 1, 0x2e3751);
    Box(x - 2, y + h + 9, 5, 2, 0x475476);
    Box(x, y + h + 11, 1, 2, 0x33405b);
}

static void Town(BOOL alternate)
{
    OutdoorSky(alternate ? 0xffc396 : 0xffebce, alternate ? 0x655ead : 0x418ee2, 48, 37);
    for (int i = 0; i < 80; i++) {
        int x = RandomBelow(WIDTH), y = 25 + RandomBelow(60);
        u32 glow = Mix(alternate ? 0xffd0b1 : 0xfff6e1, 0x586299, night, 32);
        Box(x, y, 28, 2, glow);
        Oval(x + 12, y + 2, 7, 4, glow);
        Oval(x + 19, y + 2, 5, 2, glow);
    }
    // A distant skyline behind two- and three-storey shop fronts.
    for (int x = 0; x < WIDTH; x += 16) {
        int h = 15 + RandomBelow(20);
        u32 wall = Mix(alternate ? 0x827899 : 0x8fa9c6, 0xffd2ae, RandomBelow(5), 10);
        wall = Mix(wall, 0x343760, night, 38);
        Box(x, 0, 17, h, wall);
        Box(x + 3, h, 7, 3, wall);
        for (int y = 9; y < h - 2; y += 5) {
            for (int k = 2; k < 15; k += 4) {
                u32 glass = Mix(wall, 0xfff0cc, RandomBelow(5), 10);
                Box(x + k, y, 2, 3, Mix(wall, Window(x + k, y, glass), 64 - night, 64));
            }
        }
    }
    // A clocktower breaks up the roofline once per neighbourhood.
    for (int x = 68; x < WIDTH; x += 384) {
        u32 stone = Mix(alternate ? 0xb9806d : 0xe7b587, 0x6a587c, night, 32);
        u32 trim = alternate ? 0x493755 : 0x465679;
        Box(x - 9, 0, 19, 40, stone);
        Box(x + 6, 0, 4, 40, Mix(stone, trim, 2, 5));
        Box(x - 10, 26, 21, 2, trim);
        for (int i = 0; i < 11; i++) {
            Box(x - 11 + i, 40 + i, 23 - 2 * i, 1, trim);
        }
        Box(x, 51, 1, 3, 0xffc674);
        Oval(x - 1, 34, 6, 6, trim);
        Oval(x - 1, 34, 5, 5, 0xffedb5);
        Box(x - 1, 34, 1, 4, trim);
        Box(x - 1, 34, 4, 1, trim);
    }
    static const u32 walls[] = { 0xf3cb9c, 0xffe6c6, 0xd6957d, 0xb5c6cf, 0xe9b083 };
    static const u32 roofs[] = { 0xad4f55, 0x53779a, 0x488b8e, 0xcc674b };
    for (int x = 0; x < WIDTH; x += 32) {
        int h = 14 + 7 * RandomBelow(2);
        u32 wall = walls[RandomBelow(5)], roof = roofs[RandomBelow(4)];
        u32 ink = alternate ? 0x373453 : 0x485474;
        if (alternate) {
            wall = Mix(wall, 0x654e80, 5, 10);
            roof = Mix(roof, 0x543a63, 4, 10);
        }
        wall = Mix(wall, 0x484774, night, 45);
        roof = Mix(roof, 0x252044, night, 49);
        ink = Mix(ink, 0x201e3c, night, 32);
        Box(x, 0, 32, h, wall);
        Box(x + 26, 0, 6, h, Mix(wall, ink, 3, 8));
        Box(x + 22, h, 4, 8, Mix(wall, ink, 2, 5));
        for (int j = 0; j < 6; j++) {
            Box(x + j, h + j, 32 - 2 * j, 1, Mix(roof, 0xffdfb1, j, 18));
        }
        Box(x, h - 1, 32, 2, ink);
        Box(x + 13, 1, 6, 7, ink);
        for (int y = 9; y < h - 3; y += 7) {
            for (int k = 3; k < 25; k += 7) {
                Box(x + k, y, 4, 4, ink);
                u32 glass = Window(x + k, y, 0x91c5da);
                Box(x + k + 1, y + 1, 2, 3, glass);
                Box(x + k - 1, y - 1, 6, 1, Mix(wall, Mix(0xffffff, glass, lamps, 32), 1, 2));
            }
        }
        for (int k = 2; k < 24; k += 17) {
            Box(x + k, 1, 9, 5, ink);
            Box(x + k + 1, 2, 7, 4, Window(x + k, 2, 0x92bcd3));
            Box(x + k + 4, 1, 1, 5, ink);
        }
        for (int k = 0; k < 14; k++) {
            Box(x + 1 + 2 * k, 6, 2, 2, k % 2 ? roof : 0xffe6bd);
        }
        if (RandomBelow(4) == 0) {
            Lamp(x + 30, 0, 12);
        }
    }
    Box(0, 0, WIDTH, 2, 0x796f80);
    for (tile = 0; tile < 16; tile++) {
        Oval(32, 3, 19, 3, 0x625671);
        Lamp(32, 4, 43);
        for (int side = -1; side <= 1; side += 2) {
            int x = 32 + side * 11;
            Box(x - 6, 3, 13, 7, 0xa45548);
            Box(x - 7, 8, 15, 3, 0xd98b5f);
            Oval(x, 13, 8, 5, 0x347166);
            Oval(x - 1, 15, 6, 4, 0x74a757);
            for (int k = 0; k < 8; k++) {
                Box(x - 6 + RandomBelow(12), 12 + RandomBelow(6), 2, 2, k % 2 ? 0xffbc68 : 0xff8476);
            }
        }
    }
}

static void Tree(int x, int y, int h, int layer)
{
    u32 mist = Mix(Mix(0xb2d9a1, 0xffcd83, sunset, 32), 0x74cafa, night, 32);
    int r = h / 4;
    u32 bark = Mix(0x413541, mist, layer, 5);
    Box(x - h / 14, y, h / 7, h * 2 / 3, bark);
    Box(x - h / 16, y, h / 22, h / 2, Mix(0x88604b, mist, layer, 5));
    for (int i = 0; i < h / 3; i++) {
        Box(x + i / 2, y + h / 4 + i, 2, 1, bark);
        Box(x - i / 2, y + h / 3 + i, 2, 1, bark);
    }
    for (int k = 0; k < 12; k++) {
        int px = x + RandomBelow(r * 2) - r;
        int py = y + h / 2 + k * h / 35 + RandomBelow(5);
        int size = h / 8 + RandomBelow(h / 12);
        Oval(px, py, size, size * 3 / 4, Mix(0x164447, mist, layer, 5));
        Oval(px - 1, py + 2, size - 1, size * 2 / 3, Mix(0x267058, mist, layer, 5));
        Oval(px - 2, py + size / 2, size * 2 / 3, size / 3, Mix(0x579751, mist, layer, 5));
        for (int j = 0; j < 8; j++) {
            Box(px + RandomBelow(size) - size / 2, py + RandomBelow(size), 2, 1, Mix(0x95bd5b, mist, layer, 5));
        }
    }
}

static void Toadstool(int x, int h, int r)
{
    Box(x - 3, 5, 7, h, 0xb08264);
    Box(x - 2, 6, 4, h - 4, 0xffe6a8);
    Oval(x, h + 3, r, 4, 0x7d3942);
    Oval(x, h + 4, r, 3, 0xffb36e);
    for (int j = 0; j < r; j++) {
        int w = (int)sqrtf(r * r - j * j);
        Box(x - w, h + 5 + j, 2 * w + 1, 1, 0xb43639);
        Box(x - w, h + 5 + j, w * 3 / 2, 1, j > r / 2 ? 0xff8353 : 0xe94e32);
    }
    Oval(x - r / 3, h + 5 + r / 2, 2, 2, 0xfff3c6);
    Oval(x + r / 2, h + 8, 2, 1, 0xffdeb0);
}

// A fan of arching leaves, with paired leaflets on the fern varieties.
static void Understory(int kind)
{
    BOOL fern = kind == 1 || kind == 4;
    BOOL flowers = kind == 5 || kind == 6;
    static const u32 mid[] = { 0x519949, 0x419864, 0x79ad3e, 0x36a377, 0x84b43b };
    static const u32 tip[] = { 0xa5db59, 0x7acc66, 0xc3de5c, 0x72d984, 0xe7ee7a };
    int shade = kind % 5;
    Oval(32, 3, 25, 3, 0x174636);
    for (int i = 0; i < 7; i++) {
        int lean = (i % 2 ? 1 : -1) * (i * 4 + RandomBelow(8)) + RandomBelow(7) - 3;
        int h = 43 - i * 6 + RandomBelow(10);
        if (flowers || kind == 7) {
            h = h / 2 + 1;
        }
        // Paint the whole underside first so the next stroke leaves
        // a thin shadow on the right and a light ridge along the leaf.
        for (int pass = 0; pass < 2; pass++) {
            for (int j = 0; j < 32; j++) {
                int x = 32 + lean * j / 32;
                int y = 5 + h * j / 32 + j * (32 - j) / 18;
                int w = fern ? 1 + (31 - j) % 6 : 1 + j * (32 - j) / (kind == 2 ? 86 : 50);
                if (pass == 0) {
                    Oval(x, y, w + 1, 3, 0x165740);
                } else {
                    u32 leaf = j < 12 ? 0x297749 : j < 24 ? mid[shade]
                                                          : tip[shade];
                    Box(x - w, y, w * 2, 3, leaf);
                    Box(x - w, y + 2, w, 2, j < 17 ? mid[shade] : tip[shade]);
                }
            }
        }
    }
    if (kind == 7) {
        Toadstool(38, 27, 13);
        Toadstool(18, 14, 9);
    } else if (flowers) {
        for (int i = 0; i < 4; i++) {
            int x = 13 + 12 * i, y = 24 + RandomBelow(20);
            Box(x, 9, 2, y - 9, 0x4e8d38);
            Oval(x, y, 6, 3, kind == 5 ? 0xffad43 : 0xb7e6ea);
            Oval(x, y + 1, 3, 6, kind == 5 ? 0xffe769 : 0xfffdda);
            Oval(x, y, 2, 2, 0xff9632);
        }
    }
}

static void Forest(void)
{
    OutdoorSky(0xb7dc99, 0x458c83, 44, 26);
    for (int layer = 3; layer >= 1; layer--) {
        for (int x = 0; x < WIDTH; x += layer * 9 + 12) {
            Tree(x, 0, 35 + RandomBelow(28), layer);
        }
    }
    for (int x = 0; x < WIDTH; x += 6) {
        Oval(x, 0, 6, 2 + RandomBelow(4), RandomBelow(2) ? 0x397851 : 0x528d4f);
    }
    for (tile = 0; tile < 8; tile++) {
        Oval(32, 2, 20, 2, 0x244b44);
        Tree(32, 2, 55 + RandomBelow(4), 0);
        for (int k = 0; k < 9; k++) {
            Oval(19 + RandomBelow(26), 4, 4, 2 + RandomBelow(4), k % 2 ? 0x366947 : 0x648f47);
        }
    }
    for (tile = 8; tile < 16; tile++) {
        Understory(tile - 8);
    }
}

// The flat-topped shelves in Sinnoh's tunnels break into vertical ribs.
// Stagger the joints, but carry the lip across the whole outcrop.
static void CaveShelf(int x, int w, int h, int mist)
{
    u32 ink = Mix(0x101524, 0x899ac5, mist, 10);
    u32 face = Mix(0x414967, 0xabb9e5, mist, 10);
    u32 edge = Mix(0x8489b2, 0xc3d3f7, mist, 10);
    int pitch = RandomBelow(3) - 1;
    for (int i = 0; i < w;) {
        int span = 9 + RandomBelow(14);
        if (w - i < span + 7) {
            span = w - i;
        }
        int lean = RandomBelow(7) - 3;
        int split = 2 + RandomBelow(span / 3);
        int level = RandomBelow(4);
        int cap = 2 + RandomBelow(4);
        int fault = 4 + RandomBelow(h / 2);
        u32 side = Mix(ink, face, 3 + RandomBelow(5), 10);
        for (int j = 0; j < span; j++) {
            int dx = i + j;
            int corner = 6 - (dx < w / 2 ? dx : w - dx - 1);
            int lip = h + pitch * dx / 19 + level - (corner > 0 ? corner : 0) - abs(j - split) / 6;
            for (int k = 0; k < lip; k++) {
                int d = lip - k;
                int p = j + (d * lean / 12);
                u32 rock = p < 1 || p >= span - 1 ? ink : p < split ? face : side;
                int seam = d - fault - j / 4;
                if (d <= cap - abs(j - split) / 3) {
                    rock = Mix(rock, edge, j < span - 3 ? 5 : 2, 8);
                    if (d == 1 && j < split + 2) {
                        rock = Mix(edge, 0xd8dbfc, 1, 4);
                    }
                } else if (seam == 0 && j < span - 3) {
                    rock = ink;
                } else if ((seam == 1 && j < split + 3) || (p == 1 && d < cap + 6)) {
                    rock = Mix(rock, edge, 2, 5);
                } else if (k < j / 2 || seam > 1 + j) {
                    rock = Mix(rock, ink, 2, 5);
                }
                Dot(x + dx + (pitch * d / 8), k, Mix(rock, ink, d, h + 4));
            }
        }
        i += span;
    }
}

static void CaveBoulder(int x, int y, int r, int h, int light)
{
    int peak = RandomBelow(r) - r / 2;
    u32 dark = 0x181b30;
    u32 top = Mix(0x676c90, 0xaeabc5, light, 10);
    u32 mid = Mix(0x3c4264, 0x767798, light, 10);
    for (int j = 0; j < h; j++) {
        int w = r - (j * 2 > h ? (2 * j - h) * r / (2 * h) : (h - 2 * j) * r / (3 * h));
        int left = x + j * peak / h - w;
        for (int i = 0; i <= 2 * w; i++) {
            int d = h - j + abs(i - w + r / 4) / 2 + (i + j) / 6 % 2;
            u32 c = i > w + r / 3 + j / 3 ? dark : i < w / 2 + j / 4 ? mid : Mix(dark, mid, 1, 2);
            if (d < h / 2 + 1) {
                c = i < w + 1 || j > h * 5 / 6 ? top : Mix(mid, top, 1, 2);
            } else if (d < h * 2 / 3 + 1) {
                c = mid;
            } else if (i < j / 3 + 1 || j < i / 6) {
                c = Mix(dark, mid, 1, 4);
            }
            if (j == h - 1 || (j > h / 2 && i == 1)) {
                c = Mix(top, 0xbfc4e0, 1, 2);
            }
            if (!i || !j || i == w * 2) {
                c = dark;
            }
            Dot(left + i, y + j, c);
        }
    }
}

static void CaveLight(int x, int y, int amount)
{
    u8 *p = pixels + (y * WIDTH + (x + WIDTH) % WIDTH) * 4;
    u32 rock = (p[0] << 16) | (p[1] << 8) | p[2];
    Dot(x, y, Mix(rock, 0xe7eeff, amount, 100));
}

// A broad, worn cap over darker vertical fractures. Set the cap back a
// little so more of the broken front face shows from the battle camera.
static void CavePlatform(void)
{
    for (int j = 0; j < 128; j++) {
        for (int i = 0; i < 128; i++) {
            float x = i - 63.5f, z = j - 63.5f;
            float a = atan2f(z, x);
            float joint = a * (22 / 6.2831853f) + 0.19f * sinf(11 * a);
            float face = joint - floorf(joint);
            float chip = 1.6f * sinf(7 * a) + sinf(13 * a) + 1.4f * fabsf(2 * face - 1);
            float base = sqrtf(x * x + z * z) + chip;
            if (base > 60) {
                continue;
            }
            float r = sqrtf(x * x + (z + 6) * (z + 6)) + chip;
            int light = (int)(5 - 2 * cosf(a) + 2 * sinf(23 * a));
            u32 c = 0x191e35;
            if (r < 52) {
                float streak = sinf(x * 0.32f + z * 0.4f) + cosf(z * 0.58f - x * 0.15f + sinf(x * 0.3f));
                int shade = (int)(r / 6 + streak + x / 22);
                c = Mix(0x858eb4, 0x45496d, shade, 14);
                if (r > 47 + streak) {
                    c = Mix(0x414668, 0x8c95b9, light, 10);
                }
                if (r > 50) {
                    c = Mix(0x616d94, 0xc6cae2, light, 10);
                }
                if (r > 46 + 7 * sinf(a * 9) && face < 0.12f) {
                    c = Mix(c, 0x20243c, 1, 2);
                }
            } else if (base < 58 && face > 0.08f) {
                c = Mix(0x21253c, 0x757da1, light, face < 0.4f ? 10 : 22);
                if (base > 55 || r < 54) {
                    c = Mix(c, 0x121629, 1, 2);
                }
            }
            tile = ARENA_CAVE_PLATFORM_TILE + i / TILE + 2 * (j / TILE);
            Dot(i % TILE, j % TILE, c);
        }
    }
}

// The ceiling projects over the walls in uneven, undercut layers.
static void CaveRoof(int x, int w, int low, int rise)
{
    for (int i = 0; i < w;) {
        int span = 8 + RandomBelow(17);
        int drop = RandomBelow(8);
        for (int j = 0; j < span && i + j < w; j++) {
            int dx = i + j - w / 2;
            int y = low + rise * (w / 2 - abs(dx)) / (w / 2) - drop + abs(j - span / 3) / 3;
            u32 face = j < span / 3 ? 0x343b5a : 0x212740;
            Box(x + dx, y, 1, SKY - y, 0x101425);
            Box(x + dx, y, 1, 4 + drop + j / 2, 0x181d32);
            Box(x + dx, y, 1, 1 + j / 4, face);
        }
        i += span;
    }
}

static void CavePassage(int x, BOOL deep)
{
    // Receding silhouettes. The light comes from above in the deep
    // cavern and from the far end of the tunnel near the entrance.
    for (int i = -112; i < 112; i++) {
        for (int y = 0; y < 96; y++) {
            int d = deep ? abs(i + y / 3) + abs(34 - y) : abs(i) + abs(y - 12) * 2;
            u32 light = deep ? Mix(0xb8ceff, 0x566aab, d, 54) : Mix(0xfffcff, 0xb0c3f4, d - 14, 33);
            Dot(x + i, y, Mix(light, 0x232844, d - 38, 45));
        }
    }
    CaveShelf(x - 100, 79, 58, 7);
    CaveShelf(x + 14, 85, 39, 7);
    CaveShelf(x - 39, 27, 16, 8);
    CaveShelf(x + 6, 43, 9, 8);
    if (deep) {
        CaveShelf(x - 104, 66, 75, 3);
        CaveShelf(x + 27, 58, 69, 2);
        CaveShelf(x - 94, 89, 15, 4);
        CaveShelf(x - 27, 86, 8, 2);
        CaveRoof(x, 100, 58, 9);
        CaveRoof(x - 64, 124, 54, -24);
        CaveRoof(x + 73, 132, 58, -35);
    } else {
        CaveRoof(x, 196, 16, 28);
        CaveShelf(x - 90, 62, 33, 4);
        CaveShelf(x + 23, 62, 25, 4);
        CaveShelf(x - 70, 56, 8, 3);
        CaveShelf(x + 11, 51, 5, 4);
    }
}

// The cylindrical sky samples a quarter-turn behind the world's x-z angle.
float ArenaScenery_CaveBearing(void)
{
    return (0.25f + (float)CAVE_OPENING / WIDTH) * 6.2831853f;
}

static void Cave(BOOL deep)
{
    Gradient(0x677ba8, 0x111424, 92);
    for (int x = 0; x < WIDTH; x += 43) {
        CaveShelf(x, 58, 45 + RandomBelow(54), 4);
    }

    // One bay spans roughly the width of the usual battle view. The
    // opening at 1356 falls between the far HP bar and the opposing sprite.
    for (int x = CAVE_OPENING % CAVE_BAY; x < WIDTH; x += CAVE_BAY) {
        CavePassage(x, deep);
        CaveShelf(x - 262, 144, deep ? 48 : 65, 1);
        CaveShelf(x + 109, 156, deep ? 70 : 53, 1);
        CaveShelf(x - 147, 85, deep ? 32 : 46, 2);
        CaveShelf(x + 49, 98, deep ? 23 : 38, 2);
        CaveRoof(x - 166, 220, 52, -25);
        CaveRoof(x + 153, 200, 57, -22);
        CaveShelf(x - 228, 86, deep ? 14 : 31, 0);
        CaveShelf(x + 125, 102, deep ? 38 : 17, 0);
        CaveShelf(x - 126, 84, deep ? 36 : 20, 1);
        CaveShelf(x + 33, 63, deep ? 45 : 16, 1);
        CaveShelf(x - 151, 119, 10, 0);
        CaveShelf(x + (deep ? 8 : 41), 108, 8, 0);
        for (int i = -CAVE_BAY / 2; i < CAVE_BAY / 2; i += 6 + RandomBelow(19)) {
            if (abs(i) > 24) {
                int r = 3 + RandomBelow(9);
                CaveBoulder(x + i, 0, r, r / 2 + RandomBelow(r), RandomBelow(4));
                CaveBoulder(x + i + r, 0, 4, 3 + RandomBelow(4), 2);
            }
        }
        // Thin bands of suspended dust catch the light beyond the ledges.
        for (int y = 0; y < 92; y++) {
            for (int i = -92; i < 92; i++) {
                int ray = i + (deep ? 2 : -1) * (y - 19) / 3;
                int mist = (76 - abs(i) - y) / 3;
                int beam = abs(ray) < 8 || (ray > 14 && ray < 17) ? (92 - y) / 4 : 0;
                CaveLight(x + i, y, mist + beam);
            }
        }
    }

    for (tile = 0; tile < ARENA_CAVE_PLATFORM_TILE; tile++) {
        BOOL large = tile < 8;
        Oval(32, 4, 29, 3, 0x262b45);
        int r = 11 + RandomBelow(8);
        CaveBoulder(25 + RandomBelow(14), 5, r, large ? 12 + RandomBelow(12) : 6 + RandomBelow(10), 1 + RandomBelow(6));
        for (int side = -1; side <= 1; side += 2) {
            int size = 6 + RandomBelow(6);
            CaveBoulder(32 + side * 18, 4, size, large ? size + RandomBelow(8) : size / 2, RandomBelow(6));
        }
        CaveBoulder(13 + RandomBelow(38), 3, 5, 5, 3);
    }
    CavePlatform();
}

static void Shard(int x, int y, int h, int lean)
{
    int r = h / 6 + 1;
    for (int j = 0; j < h; j++) {
        int p = x + j * lean / h;
        int w = j < h - r * 2 ? r : (h - j) / 2;
        Box(p - w, y + j, w * 2 + 1, 1, 0x48479c);
        Box(p - w, y + j, w + 1, 1, Mix(0x275da4, 0x69f3fe, j, h));
        if (j >= h - r * 2) {
            Box(p, y + j, w + 1, 1, 0x48b4e6);
        }
        Dot(p - w, y + j, 0xa2f9ff);
    }
}

static void IceCave(void)
{
    Gradient(0x678bcc, 0x171c40, 35);
    for (int layer = 0; layer < 3; layer++) {
        u32 rock = Mix(0x4c508c, 0x23254b, layer, 2);
        for (int x = 0; x < WIDTH; x += 8 + RandomBelow(17)) {
            int r = 6 + RandomBelow(16);
            int h = 6 + RandomBelow(30) - layer * 3;
            int ceiling = 12 + RandomBelow(34);
            for (int j = 0; j < 65; j++) {
                int w = r * j / 26 + 1;
                Box(x - w, ceiling + j, w * 2, 1, rock);
                Box(x, ceiling + j, w, 1, Mix(rock, 0x150f29, 1, 3));
                if (j < h) {
                    Box(x - w, h - j, w * 2, 1, rock);
                    Box(x - w, h - j, w / 2 + 1, 1, Mix(rock, 0x71c8ff, 1, 4));
                }
            }
        }
        for (int x = 0; x < WIDTH; x += 22 + RandomBelow(64)) {
            Oval(x, 0, 40, 3 + RandomBelow(4), rock);
            for (int i = -1; i <= 1; i++) {
                Shard(x + 2 * i, 1, 6 + RandomBelow(11), i * 4);
            }
        }
    }
    for (tile = 0; tile < 16; tile++) {
        Oval(32, 4, 30, 4, 0x282447);
        for (int i = -2; i <= 2; i++) {
            if (i != 0 && RandomBelow(4) == 0) {
                continue;
            }
            Shard(32 + i * 6, 6, 35 - abs(i) * 8 + RandomBelow(21), i * 6 + RandomBelow(6) - 3);
        }
        for (int j = 0; j < 8; j++) {
            Oval(11 + RandomBelow(43), 6, 6, 2 + RandomBelow(4), 0x41417c);
        }
    }
}

static void Rock(int x, int y, int r, int h, BOOL plain)
{
    u32 base = plain ? 0xab6044 : 0x655663;
    u32 light = plain ? 0xf4bd78 : 0xc5ac91;
    int peak = RandomBelow(r) - r / 2;
    for (int j = 0; j < h; j++) {
        int w = r - j * r / h * (5 + (tile % 4)) / 10;
        int left = x + peak * j / h - w;
        Box(left, y + j, 2 * w, 1, base);
        Box(left, y + j, w + (h - j) / 3, 1, Mix(base, light, 1, 2));
        Box(left, y + j, w / 3 + 1, 1, light);
        if (j * 4 > 3 * h) {
            Box(left, y + j, w * 2, 1, light);
        }
    }
}

static void Mountain(BOOL plain)
{
    OutdoorSky(plain ? 0xffdb94 : 0xffe6c1, plain ? 0x58abdc : 0x5291d0, 45, 37);
    for (int layer = 0; layer < 3; layer++) {
        u32 shade = plain ? Mix(0xe69768, 0x985253, layer, 2) : Mix(0x9cadc5, 0x515773, layer, 2);
        u32 lit = Mix(shade, 0xffdc9e, 2, 5);
        for (int x = 0; x < WIDTH; x += 27 + RandomBelow(40)) {
            int h = 19 + RandomBelow(26) - layer * 7;
            int top = plain ? 5 + RandomBelow(27) : 0;
            for (int j = 0; j < h; j++) {
                int w = top + (plain && j < h / 2 ? j / 6 : j * 3 / 2);
                int p = x + j / 3;
                Box(p - w, h - j, w * 2 + 1, 1, shade);
                Box(p - w, h - j, w, 1, lit);
                if (plain && (j == 0 || j == 3 || j == h / 2)) {
                    Box(p - w, h - j, w * 2, 1, Mix(lit, 0xffce84, 1, 2));
                }
                if (!plain && layer == 0 && j < 7 + RandomBelow(5)) {
                    Box(p - w, h - j, w, 1, 0xfff4db);
                    Box(p, h - j, w, 1, 0xc5dfed);
                }
            }
        }
        Box(0, 0, WIDTH, 3, shade);
    }
    for (tile = 0; tile < 16; tile++) {
        Oval(32, 7, 31, 6, plain ? 0x96503f : 0x514659);
        Rock(26, 8, 20, 17 + RandomBelow(32), plain);
        Rock(46, 6, 14, 9 + RandomBelow(20), plain);
        if (tile % 3) {
            Rock(15, 5, 9, 6 + RandomBelow(12), plain);
        }
    }
}

// The first eight cutouts stand at the edge of the arena. The other eight
// are short enough to scatter on the field between the platforms.
static void CactusStem(int x, int y, int h, int r)
{
    Oval(x, y + h, r, r, 0x29615d);
    Box(x - r, y, 2 * r + 1, h, 0x29615d);
    Box(x - r + 1, y + 1, r + 1, h, 0x469566);
    Box(x - r + 1, y + 2, 1, h, 0xaac66a);
    for (int j = 3; j < h; j += 5) {
        Dot(x, y + j, 0xf6d889);
    }
}

static void Desert(void)
{
    Gradient(0xffb378, 0xffd48d, 25);
    for (int y = 25; y < SKY; y++) {
        Box(0, y, WIDTH, 1, Mix(0xffd48d, 0x518fd0, y - 25, 26));
    }
    Oval(DESERT_SUN_COLUMN, 29, 14, 14, 0xffdd8d);
    Oval(DESERT_SUN_COLUMN, 29, 11, 11, 0xfff6bf);
    for (int i = 0; i < 76; i++) {
        int x = RandomBelow(WIDTH), y = 16 + RandomBelow(56);
        Box(x, y, 20 + RandomBelow(45), 1, 0xffdfae);
        Box(x + 8, y + 1, 11 + RandomBelow(13), 2, 0xffdfae);
    }
    // Sunlit and sheltered slopes meet along a curved crest.
    for (int layer = 0; layer < 3; layer++) {
        u32 sand = Mix(0xffce8a, 0xf6ac5a, layer, 2);
        u32 shadow = Mix(0xdb8570, 0xc36643, layer, 2);
        for (int x = 0; x < WIDTH; x += 75 + RandomBelow(40)) {
            int h = 20 - layer * 7 + RandomBelow(10);
            for (int y = 0; y < h; y++) {
                float t = (h - y) / (float)h;
                int crest = x + (int)(32 * t * (1 - 2 * t));
                int left = x - (int)(135 * t);
                Box(left, y, crest - left, 1, sand);
                Box(crest, y, x + (int)(68 * t) - crest + 1, 1, shadow);
                Box(left, y, 6, 1, 0xffde93);
            }
        }
    }
    Box(0, 0, WIDTH, 2, 0xf4af62);
    for (tile = 0; tile < 8; tile++) {
        int h = 38 + RandomBelow(14);
        Oval(32, 4, 24, 3, 0xc67746);
        for (int side = -1; side <= 1; side += 2) {
            int y = 16 + RandomBelow(10);
            int x = 31 + side * (11 + RandomBelow(5));
            Box(side < 0 ? x : 31, y, abs(x - 31), 6, 0x29615d);
            Box(side < 0 ? x : 31, y + 4, abs(x - 31), 2, 0x64a25e);
            CactusStem(x, y, 8 + RandomBelow(9), 3);
        }
        CactusStem(31, 5, h, 5);
        if (tile % 3) {
            Oval(29, h + 11, 5, 3, 0xe94b50);
            Box(27, h + 12, 4, 2, 0xffca64);
        }
        Rock(41, 5, 9, 10, TRUE);
        Rock(21, 4, 6, 6, TRUE);
    }
    for (tile = 8; tile < 16; tile++) {
        Oval(32, 4, 27, 4, 0xd98949);
        Rock(25, 6, 16, 10 + RandomBelow(13), TRUE);
        Rock(46, 5, 9, 9, TRUE);
        if (tile % 2) {
            CactusStem(39, 7, 22, 6);
            CactusStem(48, 7, 13, 4);
            Oval(40, 35, 5, 3, 0xf45258);
        }
    }
}

static void Palm(int x, int y, int h, int lean)
{
    for (int j = 0; j < h; j++) {
        int p = x + lean * j * j / (h * h);
        Box(p - 2, y + j, 5, 1, 0x925044);
        Box(p - 2, y + j, 3, 1, j % 5 == 0 ? 0xb46a3c : 0xe7a352);
    }
    x += lean;
    y += h;
    for (int side = -1; side <= 1; side += 2) {
        for (int k = 0; k < 3; k++) {
            int length = 23 - k * 5 + RandomBelow(4);
            for (int i = 0; i < length; i++) {
                float t = i / (float)length;
                int p = x + side * i;
                int top = y + (int)(t * (26 + k * 12 - 43 * t));
                int w = 2 + (int)(18 * t * (1 - t));
                if (i % 5 == 0) {
                    w /= 2;
                }
                Box(p, top - w, 1, w + 1, k == 0 ? 0x146553 : 0x239052);
                Box(p, top - 1, 1, 2, k == 0 ? 0x55ad50 : 0x9aca4a);
            }
        }
        Oval(x + side * 3, y - 2, 3, 3, 0x7f5230);
    }
}

static void Beach(void)
{
    OutdoorSky(0xbaeff8, 0x348acf, 46, 24);
    for (int x = 0; x < WIDTH; x += 48 + RandomBelow(70)) {
        int y = 22 + RandomBelow(32);
        u32 cloud = Mix(0xfffaf0, 0x576797, night, 32);
        Box(x, y, 43, 3, Mix(0xd3f4fd, 0x455487, night, 32));
        Oval(x + 14, y + 4, 10, 4, cloud);
        Oval(x + 25, y + 5, 8, 8, cloud);
        Box(x + 4, y + 2, 33, 3, cloud);
    }
    for (int x = 0; x < WIDTH; x += 134 + RandomBelow(144)) {
        for (int i = 0; i < 9; i++) {
            int p = x + RandomBelow(68);
            int h = 3 + RandomBelow(11);
            Oval(p, 11, 17, h, 0x408893);
            Oval(p - 3, 13, 12, h - 2, 0x63ae83);
        }
        Box(x - 12, 11, 90, 2, 0xffdb94);
    }
    for (int y = 0; y < 12; y++) {
        Box(0, y, WIDTH, 1, Mix(0x20bfc9, 0x2977b9, y, 11));
        for (int i = 0; i < 32; i++) {
            Box(RandomBelow(WIDTH), y, 3 + RandomBelow(12), 1, 0x9ce8ec);
        }
    }
    for (tile = 0; tile < 8; tile++) {
        int lean = tile % 2 ? 10 : -10;
        Oval(32, 3, 26, 3, 0xda9a59);
        Palm(32 - lean, 4, 30 + RandomBelow(9), lean);
        for (int k = 0; k < 7; k++) {
            Oval(32 - lean - 9 + RandomBelow(20), 6, 5, 2 + RandomBelow(5), k % 2 ? 0x419459 : 0x91bc4b);
        }
    }
    for (tile = 8; tile < 16; tile++) {
        Oval(32, 10, 29, 8, 0xe0a766);
        if (tile % 3 == 0) {
            // Five arms, with a bright ridge down each one.
            for (int k = 0; k < 5; k++) {
                float a = k * 1.256637f + 0.18f * tile;
                for (int j = 0; j < 27; j++) {
                    int x = 32 + (int)(sinf(a) * j);
                    int y = 19 + (int)(cosf(a) * j * 0.58f);
                    Oval(x, y, 8 - j / 4, 5 - j / 6, 0xdc583c);
                    Dot(x, y + 3, 0xffbf6a);
                }
            }
        } else {
            Oval(30, 18, 22, 13, 0xde8868);
            for (int k = -2; k <= 2; k++) {
                Oval(30 + k * 8, 19 - k * k, 6, 14 - k * k, 0xfff0ce);
                Box(30 + k * 8, 10, 3, 15 - k * k, 0xffbd9c);
            }
        }
    }
}

static void Fir(int x, int y, int h, u32 shade, u32 snow)
{
    Box(x - 2, y, 5, h / 3, shade);
    for (int k = 0; k < 4; k++) {
        int top = y + h * (11 + k * 3) / 20;
        int depth = h * (9 - k) / 20;
        // A scalloped lower edge lets the snow hang over the tips.
        int radius = depth * 2 / 3;
        for (int i = -radius; i <= radius; i++) {
            int tip = top - abs(i) * 3 / 2;
            int base = top - depth + (radius - abs(i)) / 3;
            int sag = (abs(i + k) % 4) * depth / 25;
            int cap = base + depth / 4 - sag;
            u32 leaf = i < 0 ? Mix(shade, 0x4cb4b7, 1, 3) : shade;
            Box(x + i, base - sag, 1, tip - base + sag + 1, leaf);
            if (tip >= cap) {
                Box(x + i, cap, 1, tip - cap + 1, i <= 0 ? snow : Mix(snow, shade, 1, 4));
            }
        }
    }
}

static void Snowfield(void)
{
    Gradient(0xfde5df, 0x779add, 46);
    for (int x = 0; x < WIDTH; x += 33 + RandomBelow(62)) {
        int h = 20 + RandomBelow(20);
        for (int j = 0; j < h; j++) {
            int w = j * 3 / 2;
            Box(x - w, h - j, w, 1, 0xfdf3fc);
            Box(x, h - j, w + 1, 1, 0x9cb6df);
            Box(x + j / 2, h - j, j / 2, 1, 0xc4d8ed);
        }
    }
    for (int x = 0; x < WIDTH; x += 5 + RandomBelow(7)) {
        Fir(x, 0, 9 + RandomBelow(18), 0x6485ad, 0xc2dcf3);
    }
    for (int x = 0; x < WIDTH; x += 20) {
        Oval(x, 0, 30, 2 + RandomBelow(5), 0xd9ecfa);
    }
    for (tile = 0; tile < 8; tile++) {
        Oval(32, 4, 28, 4, 0x95b5de);
        Fir(32, 5, 45 + RandomBelow(13), 0x295074, 0xf3fbff);
        if (tile % 3 != 1) {
            Fir(tile % 2 ? 49 : 14, 4, 24 + tile * 2, 0x356584, 0xd4eafa);
        }
        Oval(30, 5, 15, 3, 0xeaf7ff);
    }
    for (tile = 8; tile < 16; tile++) {
        Oval(32, 5, 30, 5, 0x94b2dc);
        for (int k = 0; k < 3; k++) {
            int h = 7 + RandomBelow(18);
            int x = 13 + k * 16;
            Oval(x, 6, 13, h, 0x607a9c);
            Oval(x - 1, 10 + h / 2, 13, h / 2 + 1, 0xc9dff5);
            Oval(x - 4, 11 + h / 2, 10, h / 2, 0xfafdff);
        }
    }
}

// The room wall wraps at the same seam as the outdoor panorama. Each of
// the four wings has a central bay facing the court and five side bays.
static void Diamond(int x, int y, int r, int h, u32 color)
{
    for (int j = -h; j <= h; j++) {
        int w = r * (h - abs(j)) / h;
        Box(x - w, y + j, 2 * w + 1, 1, color);
    }
}

static void Column(int x, u32 shade, u32 stone, u32 trim)
{
    Box(x - 13, 0, 27, SKY, shade);
    for (int i = -10; i <= 10; i++) {
        int light = 14 - abs(i + 3) - (i % 5 == 0 ? 5 : 0);
        Box(x + i, 12, 1, 89, Mix(shade, stone, light, 14));
    }
    for (int i = 0; i < 2; i++) {
        int y = i ? 98 : 3;
        Box(x - 16, y, 33, 11, shade);
        Box(x - 14, y + 2, 29, 6, stone);
        Box(x - 16, y + 7, 33, 2, trim);
        Box(x - 12, y + 10, 25, 1, trim);
    }
    Diamond(x, 90, 6, 9, shade);
    Diamond(x, 90, 4, 6, trim);
}

static void Observatory(int x, BOOL center)
{
    // Lancet windows, a starry sky and a low silhouette of distant towers.
    for (int i = -47; i <= 47; i++) {
        int top = 111 - abs(i) / 2 - i * i / 90;
        Box(x + i, 12, 1, top - 8, 0x8764ae);
        Box(x + i, 14, 1, top - 13, 0x151538);
        for (int y = 18; y < top - 5; y++) {
            u32 sky = Mix(0xe482b4, 0x643aa0, y - 18, 30);
            Dot(x + i, y, Mix(sky, 0x19184f, y - 48, 46));
        }
    }
    for (int k = 0; k < 64; k++) {
        int sx = RandomBelow(78) - 39;
        int sy = 34 + RandomBelow(63 - abs(sx));
        int r = k % 10 == 0 ? 2 : 0;
        Box(x + sx - r, sy, 2 * r + 1, 1, 0xf6c8fe);
        Box(x + sx, sy - r, 1, 2 * r + 1, 0xffeff2);
    }
    for (int i = -46; i < 44; i += 6) {
        int h = 3 + RandomBelow(14);
        Box(x + i, 18, 7, h, 0x352255);
        if (h > 10) {
            Diamond(x + i + 3, 17 + h, 4, 9, 0x352255);
        }
        Dot(x + i + 2, 16 + h, 0xffb688);
    }
    if (center) {
        Oval(x, 64, 21, 21, 0x9463c9);
        Oval(x, 64, 18, 18, 0xffe6a3);
        Oval(x + 6, 68, 15, 15, 0x483484);
        Diamond(x + 7, 68, 3, 7, 0xffedb7);
    }
    for (int side = -1; side <= 1; side += 2) {
        int post = x + side * (center ? 29 : 19);
        Box(post - 1, 17, 3, center ? 70 : 83, 0x2d1f58);
        Box(post, 17, 1, 66, 0x9878c3);
        Diamond(post, 45, 6, 10, 0x40235b);
        Diamond(post, 45, 3, 7, 0xfac37d);
    }
    Box(x - 49, 12, 99, 5, 0x171439);
    Box(x - 49, 16, 99, 1, 0xe7a66e);
}

static void SunGallery(int x, BOOL center)
{
    // Stepped bronze frames and a fan of sunbeams above the jade panels.
    for (int i = -49; i <= 49; i++) {
        int top = 109 - abs(i) / 11 * 7;
        Box(x + i, 10, 1, top, 0x734423);
        Box(x + i, 15, 1, top - 7, 0xffcf6a);
        Box(x + i, 16, 1, top - 12, 0x5a3926);
        for (int y = 28; y < top; y++) {
            float angle = atan2f(i, y - 24);
            u32 ray = cosf(angle * 28) < 0 ? 0xf2a946 : 0xffda73;
            Dot(x + i, y, Mix(0xfff9cd, ray, y - 28, 62));
        }
    }
    for (int i = -42; i <= 42; i += 14) {
        int height = 50 - abs(i) / 2;
        Box(x + i - 1, 29, 3, height, 0x9e6023);
        Box(x + i, 29, 1, height, 0xffeb9c);
        Diamond(x + i, 29 + height, 3, 5, 0xd98932);
    }
    Box(x - 49, 9, 99, 20, 0x21464b);
    Box(x - 49, 26, 99, 3, 0xc07d2c);
    Box(x - 49, 28, 99, 1, 0xffef99);
    for (int i = -40; i <= 40; i += 16) {
        Diamond(x + i, 17, 5, 5, 0xd19943);
        Diamond(x + i, 17, 3, 3, 0x35786c);
    }
    if (center) {
        for (int i = 0; i < 16; i++) {
            float a = i * 0.39269908f;
            Diamond(x + (int)(cosf(a) * 28), 56 + (int)(sinf(a) * 28), 4, 6, 0xaf6224);
        }
        Oval(x, 56, 23, 23, 0x985a22);
        Oval(x, 56, 21, 21, 0xffe079);
        Oval(x, 56, 17, 17, 0x21505a);
        Diamond(x, 56, 11, 16, 0xffda65);
        Diamond(x, 56, 7, 11, 0xfff9bf);
    }
}

static void Lantern(int x, int y)
{
    Box(x - 1, y - 23, 3, 12, 0xf39235);
    Box(x - 6, y - 14, 13, 29, 0x3c1b2b);
    Oval(x, y, 11, 12, 0xb72331);
    Oval(x, y, 8, 12, 0xf24b26);
    Oval(x, y, 5, 11, 0xffae41);
    for (int j = -8; j <= 8; j += 4) {
        Box(x - 8, y + j, 17, 1, 0xe45128);
    }
    Box(x - 6, y + 12, 13, 1, 0xffc867);
}

static void LanternHall(int x, BOOL center)
{
    if (center) {
        Oval(x, 58, 52, 52, 0x2a1325);
        Oval(x, 58, 49, 49, 0xe29b52);
        Oval(x, 58, 46, 46, 0x512139);
        for (int j = -43; j <= 43; j++) {
            int w = (int)sqrtf(43 * 43 - j * j);
            Box(x - w, 58 + j, 2 * w + 1, 1, Mix(0xffbf6b, 0xb53f57, j + 15, 54));
        }
        Oval(x + 8, 63, 18, 18, 0xffed9d);
        for (int i = -39; i <= 39; i++) {
            int h = 20 - abs(i + 16) / 2 + (int)(3 * sinf(i * 0.21f));
            Box(x + i, 39, 1, h, 0x9c3542);
            Box(x + i, 38, 1, 12 - abs(i - 19) / 3, 0x562334);
        }
        // The silhouette of a tiered roof on the ridge outside the moon gate.
        Box(x - 17, 44, 2, 35, 0x502035);
        for (int k = 0; k < 3; k++) {
            int y = 52 + k * 8;
            Box(x - 23 + k, y - 6, 14 - 2 * k, 7, 0x502035);
            for (int i = -12 + k; i <= 12 - k; i++) {
                int rise = abs(i) > 8 ? 2 : 5 - abs(i) / 2;
                Box(x - 16 + i, y, 1, rise, 0x502035);
            }
            Box(x - 20, y - 4, 2, 2, 0xff9f4b);
            Box(x - 15, y - 4, 2, 2, 0xff9f4b);
        }
        Box(x - 35, 24, 71, 15, 0x4a1c30);
        for (int i = -28; i <= 28; i += 7) {
            Box(x + i, 29, 2, 18, 0x311427);
        }
        Box(x - 41, 46, 83, 3, 0x491526);
    } else {
        for (int i = -47; i <= 47; i++) {
            for (int j = 22; j < 93; j++) {
                u32 paper = Mix(0xffcb76, 0xbc4938, abs(i) + abs(j - 51), 78);
                Dot(x + i, j, paper);
            }
        }
        for (int i = -48; i <= 48; i += 12) {
            Box(x + i - 1, 20, 2, 74, 0x6c2229);
        }
        for (int j = 21; j <= 94; j += 12) {
            Box(x - 48, j, 97, 2, 0x6c2229);
        }
        Box(x - 2, 20, 5, 76, 0x3c1526);
    }
    for (int i = 0; i < 3; i++) {
        Box(x - 64, 7 + i * 5, 128, 3, 0x9f352c);
        Box(x - 64, 104 + i * 5, 128, 3, 0x9f352c);
    }
    for (int side = -1; side <= 1; side += 2) {
        if (center) {
            continue;
        }
        int p = x + side * 36;
        Box(p, 75, 2, 34, 0x391522);
        Lantern(p, 69);
    }
}

static void SteelBay(int x, BOOL center)
{
    // Recessed blast doors with clipped corners, vents and warning stripes.
    for (int j = 0; j < 96; j++) {
        int w = 51 - (abs(j - 48) > 33 ? abs(j - 48) - 33 : 0);
        Box(x - w, j + 9, 2 * w + 1, 1, 0x152436);
        Box(x - w + 4, j + 9, 2 * w - 7, 1, 0x697f94);
        Box(x - w + 6, j + 9, 2 * w - 11, 1, 0x28374d);
    }
    if (center) {
        Box(x - 1, 11, 3, 89, 0x101e2b);
        for (int j = 0; j < 6; j++) {
            Box(x - 38, 16 + j * 15, 77, 2, 0x132235);
        }
        Oval(x, 56, 26, 26, 0x182435);
        Oval(x, 56, 22, 22, 0x51cbec);
        Oval(x, 56, 19, 19, 0x263e52);
        Box(x - 23, 53, 47, 6, 0x162635);
        Oval(x, 56, 10, 10, 0x122238);
        Oval(x, 56, 6, 6, 0xafedff);
    } else {
        for (int i = -1; i <= 1; i += 2) {
            Box(x + 19 * i - 15, 28, 31, 57, 0x111f2f);
            for (int j = 0; j < 9; j++) {
                Box(x + 19 * i - 14, 30 + j * 6, 29, 3, 0x405a71);
                Box(x + 19 * i - 14, 32 + j * 6, 29, 1, 0x6c8499);
            }
        }
    }
    for (int i = -32; i < 32; i++) {
        for (int j = 0; j < 6; j++) {
            Dot(x + i, 9 + j, ((i + j + 32) % 12 < 6) ? 0xeaaa3e : 0x142436);
        }
    }
    Box(x - 27, 95, 55, 3, 0x65dfff);
    Box(x - 23, 96, 47, 1, 0xe6ffff);
    Box(x - 10, 108, 21, 3, 0x0e1c2a);
    for (int i = -8; i <= 8; i += 5) {
        Box(x + i, 109, 3, 2, i == 7 ? 0xf59747 : 0x4de8ff);
    }
}

static void GrandHall(int x, BOOL center)
{
    // Vaulted windows alternate blue and scarlet glass around a brass door.
    BOOL blue = (x / 128) % 2 == 0;
    u32 glass = blue ? 0x4267b4 : 0xb74360;
    Oval(x, 62, 49, 49, 0x606580);
    Box(x - 49, 11, 99, 52, 0x606580);
    Oval(x, 62, 46, 46, 0xffdf9a);
    Box(x - 46, 11, 93, 52, 0xffdf9a);
    Oval(x, 62, 42, 42, glass);
    Box(x - 42, 11, 85, 52, glass);
    if (center) {
        for (int i = -40; i < 40; i += 20) {
            Box(x + i, 20, 20, 53, 0x282e57);
            Box(x + i + 2, 24, 16, 46, 0xb48a53);
            Box(x + i + 4, 26, 12, 42, 0x455487);
            Diamond(x + i + 10, 48, 5, 15, 0xffdd85);
        }
        Oval(x, 78, 24, 24, 0x37406a);
        Oval(x, 78, 21, 21, 0xffe399);
        Oval(x, 78, 18, 18, 0xb94455);
        for (int j = 0; j < 19; j++) {
            int w = (int)sqrtf(324 - j * j);
            Box(x - w, 78 - j, 2 * w + 1, 1, 0xfff9dd);
        }
        Box(x - 19, 76, 39, 5, 0x51344c);
        Oval(x, 78, 8, 8, 0x51344c);
        Oval(x, 78, 5, 5, 0xffe399);
        for (int i = 0; i < 6; i++) {
            int w = 62 - i * 3;
            Box(x - w, i * 4, 2 * w + 1, 4, 0x8687a1);
            Box(x - w, i * 4 + 2, 2 * w + 1, 2, 0xffefd7);
            Box(x - w / 2, i * 4, w, 4, i % 2 ? 0x93334f : 0xb74257);
        }
    } else {
        for (int i = -2; i <= 2; i++) {
            int p = x + 15 * i;
            int h = 74 - i * i * 4;
            Box(p - 6, 18, 13, h, 0xfff6cc);
            for (int y = 0; y < h - 6; y++) {
                Box(p - 6, 21 + y, 13, 1, Mix(0xfff9df, glass, y + 9, h));
            }
            for (int j = 33; j < 18 + h; j += 19) {
                Diamond(p, j, 6, 9, glass);
                Diamond(p, j, 3, 5, 0xffdf96);
            }
        }
        Box(x - 48, 8, 97, 9, 0xa39cb0);
        Box(x - 48, 12, 97, 5, 0xeee2cd);
        Box(x - 48, 16, 97, 2, 0xe9a954);
    }
}

// Free-standing objects use a transparent cutout, so their bases stay
// grounded as the camera moves independently of the painted walls.
static void RoomFixture(int field)
{
    BOOL steel = field == 15;
    u32 bronze = steel ? 0x688299 : 0xc98b47;
    u32 highlight = steel ? 0x9feafa : 0xffdf85;
    u32 ink = field == 14 ? 0x351b29 : 0x212139;
    Oval(32, 3, 20, 3, ink);
    Box(21, 4, 23, 5, bronze);
    Box(25, 9, 15, 17, ink);
    Box(27, 9, 3, 18, bronze);
    Box(24, 9, 17, 2, highlight);
    Box(20, 25, 25, 5, bronze);
    Box(18, 29, 29, 2, highlight);
    switch (field) {
    case 12:
        Diamond(32, 47, 10, 15, 0xc779ff);
        Diamond(32, 47, 7, 13, 0x794cd5);
        Diamond(30, 50, 4, 9, 0x8be4ff);
        Diamond(31, 51, 2, 6, 0xe6fcff);
        break;
    case 13:
        for (int side = -1; side <= 1; side += 2) {
            Oval(32 + side * 11, 48, 8, 8, bronze);
            Oval(32 + side * 11, 48, 5, 5, ink);
        }
        Box(29, 30, 7, 15, bronze);
        Oval(32, 49, 13, 11, bronze);
        Box(20, 50, 25, 7, bronze);
        Box(18, 55, 29, 3, highlight);
        Box(23, 46, 4, 9, highlight);
        Diamond(32, 49, 4, 6, 0x327e74);
        break;
    case 14:
        Lantern(32, 43);
        for (int i = 0; i < 4; i++) {
            Box(16 + i * 3, 56 + i * 2, 33 - i * 6, 2, ink);
        }
        break;
    case 15:
        Box(22, 14, 21, 43, ink);
        Box(24, 14, 17, 39, 0x327ea8);
        Box(27, 14, 11, 39, 0x55dffb);
        for (int j = 0; j < 6; j++) {
            Box(24, 16 + j * 6, 17, 1, 0x213a5a);
        }
        Box(20, 53, 25, 4, bronze);
        break;
    case 46:
        Oval(32, 46, 11, 13, 0xff9f40);
        Oval(32, 45, 8, 11, 0xffd967);
        Oval(32, 45, 5, 9, 0xfffbe0);
        Box(30, 29, 5, 7, bronze);
        Box(20, 34, 25, 4, bronze);
        Box(20, 55, 25, 3, bronze);
        Diamond(32, 59, 5, 4, highlight);
        break;
    }
}

static void Room(int field)
{
    u32 wall, trim, stone;
    switch (field) {
    case 12:
        wall = 0x201944;
        stone = 0x624f9b;
        trim = 0xe7b279;
        break;
    case 13:
        wall = 0x143036;
        stone = 0xc58a42;
        trim = 0xffde80;
        break;
    case 14:
        wall = 0x381726;
        stone = 0xc6432f;
        trim = 0xffbd66;
        break;
    case 15:
        wall = 0x152334;
        stone = 0x566e89;
        trim = 0x71dcff;
        break;
    default:
        wall = 0x656587;
        stone = 0xfff1de;
        trim = 0xf4c66b;
        break;
    }
    Gradient(wall, Mix(wall, stone, 1, 3), SKY);
    for (int x = 0; x < WIDTH; x += 128) {
        BOOL center = x % 768 == 0;
        switch (field) {
        case 12:
            Observatory(x, center);
            break;
        case 13:
            SunGallery(x, center);
            break;
        case 14:
            LanternHall(x, center);
            break;
        case 15:
            SteelBay(x, center);
            break;
        case 46:
            GrandHall(x, center);
            break;
        }
    }
    for (int x = 64; x < WIDTH; x += 128) {
        Column(x, wall, stone, trim);
        if (field == 15) {
            Box(x - 12, 12, 25, 88, 0x1f2c3c);
            for (int side = -1; side <= 1; side += 2) {
                for (int i = 0; i < 17; i++) {
                    int p = x + side * (i + 7);
                    Box(p, 81 + i, 1, 21, 0x232e40);
                    Box(p, 83 + i, 1, 10, 0x637186);
                    Box(p, 83 + i, 1, 2, 0x95a3af);
                }
                for (int i = 18; i <= 90; i += 17) {
                    Box(x + side * 9 - 1, i, 3, 3, 0x8192a3);
                }
            }
            Box(x - 4, 19, 9, 63, 0x102136);
            Box(x - 2, 21, 5, 59, trim);
        } else if (field == 46) {
            for (int i = -11; i <= 11; i++) {
                Box(x + i, 36 + abs(i), 1, 58 - abs(i), x / 128 % 2 ? 0xb33049 : 0x35569f);
                Box(x + i, 36 + abs(i), 1, 2, trim);
            }
            Diamond(x, 66, 7, 13, trim);
            Diamond(x, 66, 4, 8, stone);
        }
    }
    Box(0, 0, WIDTH, 3, wall);
    Box(0, 3, WIDTH, 1, trim);
    Box(0, 113, WIDTH, 8, wall);
    Box(0, 114, WIDTH, 2, trim);
    tile = 0;
    RoomFixture(field);
}

// Recessed square lamps and unlit blocks share the same stepped frame.
static void ChampionBlock(int x, int y, int size, BOOL lit)
{
    static const u32 frame[] = { 0x17181c, 0x838388, 0x545457, 0x323234, 0x272729 };
    static const u32 lamp[] = { 0x63635d, 0x959581, 0xc3c3a9, 0xebeaca, 0xfffce0 };
    for (int i = 0; i < size / 2; i++) {
        int step = i * 9 / (size / 2);
        u32 face = step < 4 ? frame[step] : (lit ? lamp[step - 4] : frame[4]);
        int w = size - 2 * i;
        Box(x + i, y + i, w, w, face);
        if (step == 1) {
            Box(x + i, y + i, w, 1, 0x4a4b50);
            Box(x + i, y + size - i - 1, w, 1, 0xa2a3a5);
        }
    }
}

static void ChampionElevator(void)
{
    // The glass shaft sits between the two rear piers. The silver panels
    // and the red and gold trim upstairs show through the smoked glass.
    Box(-43, 0, 87, SKY, 0x202728);
    Box(-38, 0, 77, SKY, 0x303134);
    for (int y = 10; y < SKY; y++) {
        for (int x = -34; x <= 34; x++) {
            int edge = abs(x);
            u32 back = Mix(0x64686c, 0xa2a5a6, y % 42, 42);
            if (edge < 2 || y % 42 < 3) {
                back = 0x5c6061;
            }
            if (y >= 64) {
                back = Mix(0xad8336, 0x544e42, edge - 17, 15);
                if (y >= 70 && edge < 23) {
                    back = Mix(0x882e2d, 0x683733, edge - 11, 12);
                }
            }
            u32 glass = Mix(back, 0x26373e, 2, 10);
            glass = Mix(glass, 0x232528, edge - 11, 27);
            // End the glint below the top row, which extends to the ceiling.
            int streak = x + 26 - y / 2;
            if ((streak >= 0 && streak < 8) || streak == 11) {
                glass = Mix(glass, 0xc3eeff, 1, 7);
            }
            Dot(x, y, glass);
        }
    }
    for (int y = 45; y < SKY; y += 46) {
        Box(-36, y, 73, 7, 0x303033);
        Box(-36, y, 73, 1, 0x222326);
        Box(-36, y + 6, 73, 1, 0x45464a);
    }
    Box(-43, 5, 87, 4, 0x20564e);
    Box(-43, 6, 87, 1, 0x37c7a6);

    // Cutout one lies flat at the foot of the shaft. Match the court's
    // graphite tiles and teal inlay, with a satin silver bevel.
    tile = 1;
    for (int y = 0; y < TILE; y++) {
        int edge = y < TILE / 2 ? y : TILE - 1 - y;
        Box(0, y, TILE, 1, Mix(0xb7b9b8, 0x73767a, y, 63));
        if (edge >= 4) {
            int inset = edge < 8 ? 12 - edge : 4;
            Box(inset, y, TILE - 2 * inset, 1, Mix(0x585a60, 0x34363b, y, 63));
            Box(27, y, 10, 1, 0x243b3d);
            Box(29, y, 6, 1, Mix(0x28c5b2, 0x197c74, y, 63));
        }
    }
    for (int side = -1; side <= 1; side += 2) {
        for (int j = -1; j <= 1; j++) {
            int p = 32 + side * (j ? 14 : 22);
            Oval(p, 32 + 14 * j, 4, 4, 0x202126);
            Oval(p, 31 + 14 * j, 4, 3, Mix(0x414348, 0x2b2c31, j + 1, 2));
        }
    }
}

static void ChampionRoom(void)
{
    // Silver wall panels behind the dark piers.
    Gradient(0x28282d, 0x545459, SKY);
    for (int x = 0; x < WIDTH; x += 64) {
        for (int y = 6; y < SKY; y += 42) {
            Box(x + 1, y, 62, 40, 0x69696d);
            Box(x + 2, y + 1, 60, 38, 0x49494d);
            for (int i = 0; i < 36; i++) {
                Box(x + 3, y + 2 + i, 58, 1, Mix(0x56565b, 0x858588, i, 36));
            }
        }
    }
    Box(0, 0, WIDTH, 6, 0x191a1e);
    Box(0, 5, WIDTH, 1, 0x86868a);
    Box(0, 92, WIDTH, 2, 0xc0bda1);
    for (int x = 0; x < WIDTH; x += 768) {
        for (int side = -1; side <= 1; side += 2) {
            for (int i = 0; i < 3; i++) {
                int p = x + side * (64 + i * 128);
                Box(p - 21, 0, 43, SKY, 0x26262a);
                Box(p - 18, 0, 37, SKY, 0x4b4b50);
                Box(p - 14, 0, 29, SKY, 0x37373b);
                Box(p - 12, 0, 25, SKY, 0x303034);
                Box(p - 21, 0, 43, 4, 0x202126);
                Box(p - 18, 99, 37, 2, 0x8c8a7a);
            }
            int p = x + side * 294;
            ChampionBlock(p - 19, 3, 38, FALSE);
            ChampionBlock(p - 19, 41, 38, TRUE);
            ChampionBlock(p - 19 - side * 38, 3, 38, TRUE);
            ChampionBlock(p - 19 + side * 38, 3, 38, FALSE);
        }
    }
    ChampionElevator();

    // The pair of towers at the edge of the court face one another.
    // Show the inset top of the lower block and the inside face of the stack.
    tile = 0;
    Oval(32, 3, 31, 3, 0x191a1e);
    static const u32 lid[] = { 0x828285, 0x39383a, 0x848477, 0xb5b599 };
    for (int i = 7; i > 0; i--) {
        int edge = i < 5 ? i - 1 : 7 - i;
        Box(5 + i, 8 + i / 2, 26, 52, 0x39393e);
        Box(6 + i, 58 + i / 2, 25, 2, 0x919195);
        Box(30 + i, 9 + i / 2, 1, 50, i == 7 ? 0x66666a : 0x222326);
        Box(31 + i, 2 + i, 25, 26, 0x535459);
        for (int j = 0; j <= edge; j++) {
            Box(31 + i + 3 * j, 27 + i, 26 - 6 * j, 1, lid[j]);
        }
    }
    ChampionBlock(5, 8, 26, FALSE);
    ChampionBlock(5, 34, 26, TRUE);
    ChampionBlock(31, 2, 26, TRUE);
}

static void StarrySky(void)
{
    Gradient(0x090d28, 0x23356e, 55);
    static const u32 colors[] = { 0x9fe5ff, 0xffdf9c, 0xc2b9ff, 0xf2fbff };
    for (int i = 0; i < 3000; i++) {
        int x = RandomBelow(WIDTH), y = 4 + RandomBelow(SKY - 8);
        int size = RandomBelow(48);
        u32 color = colors[RandomBelow(NELEMS(colors))];
        if (size < 2) {
            int r = size + 2;
            Box(x - r + 1, y, r * 2 - 1, 1, color);
            Box(x, y - r, 1, r * 2 + 1, color);
            if (r == 3) {
                Box(x - 1, y - 1, 3, 3, Mix(0x263e79, color, 1, 2));
            }
            color = 0xffffff;
        } else {
            color = Mix(0x304890, color, 1 + RandomBelow(6), 7);
        }
        Dot(x, y, color);
        // Only stars get a twinkle phase. The sky itself stays opaque.
        pixels[(y * WIDTH + x) * 4 + 3] = RandomBelow(255);
    }
}

int ArenaScenery_Load(int field, ArenaLight light)
{
    static int loaded;
    int gold = (int)(light.sunset * 32 + 0.5f);
    int blue = (int)(light.night * 32 + 0.5f);
    int glow = field == 2 || field == 3 ? (int)(light.lamps * 32 + 0.5f) : 0;
    if (field == loaded && gold == sunset && blue == night && glow == lamps) {
        return loaded;
    }
    if ((field < 2 || field > 7) && field != 9 && field != 10
        && (field < 12 || field > 16) && field != 18 && field != 19 && field != 37 && field != 46
        && field != ARENA_SCENE_CHAMPION_ROOM) {
        return 0;
    }
    pixels = calloc(WIDTH * (SKY + TILE), 4);
    if (!pixels) {
        return 0;
    }
    sunset = gold;
    night = blue;
    lamps = glow;
    seed = 0x37b0ac91u + field;
    tile = -1;
    switch (field) {
    case 2:
    case 3:
        Town(field == 3);
        break;
    case 4:
    case 5:
        Cave(field == 5);
        break;
    case 37:
        IceCave();
        break;
    case 6:
        Forest();
        break;
    case 7:
    case 16:
        Mountain(field == 16);
        break;
    case 9:
        Desert();
        break;
    case 10:
        Beach();
        break;
    case 12:
    case 13:
    case 14:
    case 15:
    case 46:
        Room(field);
        break;
    case ARENA_SCENE_CHAMPION_ROOM:
        ChampionRoom();
        break;
    case 18:
        StarrySky();
        break;
    case 19:
        Snowfield();
        break;
    }
    SIM_SetArenaTexture(2, pixels, WIDTH, SKY + TILE);
    free(pixels);
    pixels = NULL;
    loaded = field;
    return loaded;
}
