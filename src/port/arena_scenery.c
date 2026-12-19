// Wraparound pixel scenery for BW battles. One RGBA texture contains the
// horizon (bottom 128 rows) and sixteen 64px cutouts for the field above it.
// Draw it once on a change of environment, never per frame.
#include "port/arena_scenery.h"

#include <math.h>
#include <nitro.h>
#include <simulator/sim.h>
#include <stdlib.h>

enum {
    WIDTH = 3072,
    SKY = 128,
    TILE = 64
};
static u8 *pixels;
static int tile;
static u32 seed;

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

static void Lamp(int x, int y, int h)
{
    Box(x - 1, y, 3, h, 0x374662);
    Box(x, y + 2, 1, h - 1, 0x7787a0);
    Box(x - 2, y, 5, h / 6, 0x344055);
    Box(x - 3, y + h, 7, 9, 0x33405b);
    Box(x - 2, y + h + 1, 5, 6, 0xffc478);
    Box(x - 1, y + h + 2, 3, 5, 0xfff4bc);
    Box(x - 4, y + h + 8, 9, 1, 0x2e3751);
    Box(x - 2, y + h + 9, 5, 2, 0x475476);
    Box(x, y + h + 11, 1, 2, 0x33405b);
}

static void Town(BOOL evening)
{
    Gradient(evening ? 0xffc396 : 0xffebce, evening ? 0x655ead : 0x418ee2, 48);
    for (int i = 0; i < 80; i++) {
        int x = RandomBelow(WIDTH), y = 25 + RandomBelow(60);
        u32 glow = evening ? 0xffd0b1 : 0xfff6e1;
        Box(x, y, 28, 2, glow);
        Oval(x + 12, y + 2, 7, 4, glow);
        Oval(x + 19, y + 2, 5, 2, glow);
    }
    // A distant skyline behind two- and three-storey shop fronts.
    for (int x = 0; x < WIDTH; x += 16) {
        int h = 15 + RandomBelow(20);
        u32 wall = Mix(evening ? 0x827899 : 0x8fa9c6, 0xffd2ae, RandomBelow(5), 10);
        Box(x, 0, 17, h, wall);
        Box(x + 3, h, 7, 3, wall);
        for (int y = 9; y < h - 2; y += 5) {
            for (int k = 2; k < 15; k += 4) {
                Box(x + k, y, 2, 3, Mix(wall, 0xfff0cc, RandomBelow(5), 10));
            }
        }
    }
    // A clocktower breaks up the roofline once per neighbourhood.
    for (int x = 68; x < WIDTH; x += 384) {
        u32 stone = evening ? 0xb9806d : 0xe7b587;
        u32 trim = evening ? 0x493755 : 0x465679;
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
        u32 ink = evening ? 0x373453 : 0x485474;
        if (evening) {
            wall = Mix(wall, 0x654e80, 5, 10);
            roof = Mix(roof, 0x543a63, 4, 10);
        }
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
                Box(x + k + 1, y + 1, 2, 3, evening ? 0xffcc79 : 0x91c5da);
                Box(x + k - 1, y - 1, 6, 1, Mix(wall, 0xffffff, 1, 2));
            }
        }
        for (int k = 2; k < 24; k += 17) {
            Box(x + k, 1, 9, 5, ink);
            Box(x + k + 1, 2, 7, 4, evening ? 0xffb066 : 0x92bcd3);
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
    u32 mist = 0xb2d9a1;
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

static void Forest(void)
{
    Gradient(0xb7dc99, 0x458c83, 44);
    for (int layer = 3; layer >= 1; layer--) {
        for (int x = 0; x < WIDTH; x += layer * 9 + 12) {
            Tree(x, 0, 35 + RandomBelow(28), layer);
        }
    }
    for (int x = 0; x < WIDTH; x += 6) {
        Oval(x, 0, 6, 2 + RandomBelow(4), RandomBelow(2) ? 0x397851 : 0x528d4f);
    }
    for (tile = 0; tile < 16; tile++) {
        Oval(32, 2, 20, 2, 0x244b44);
        Tree(32, 2, 55 + RandomBelow(4), 0);
        for (int k = 0; k < 9; k++) {
            Oval(19 + RandomBelow(26), 4, 4, 2 + RandomBelow(4), k % 2 ? 0x366947 : 0x648f47);
        }
    }
}

static void Shard(int x, int y, int h, int lean, BOOL warm)
{
    int r = h / 6 + 1;
    for (int j = 0; j < h; j++) {
        int p = x + j * lean / h;
        int w = j < h - r * 2 ? r : (h - j) / 2;
        Box(p - w, y + j, w * 2 + 1, 1, warm ? 0xb54c53 : 0x48479c);
        Box(p - w, y + j, w + 1, 1, Mix(warm ? 0xc36a4a : 0x275da4, warm ? 0xffdf74 : 0x69f3fe, j, h));
        if (j >= h - r * 2) {
            Box(p, y + j, w + 1, 1, warm ? 0xffac5c : 0x48b4e6);
        }
        Dot(p - w, y + j, warm ? 0xffec9a : 0xa2f9ff);
    }
}

static void Cave(BOOL warm)
{
    Gradient(warm ? 0xc77755 : 0x678bcc, warm ? 0x382037 : 0x171c40, 35);
    for (int layer = 0; layer < 3; layer++) {
        u32 rock = Mix(warm ? 0x814256 : 0x4c508c, warm ? 0x412235 : 0x23254b, layer, 2);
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
                    Box(x - w, h - j, w / 2 + 1, 1, Mix(rock, warm ? 0xff9856 : 0x71c8ff, 1, 4));
                }
            }
        }
        for (int x = 0; x < WIDTH; x += 22 + RandomBelow(64)) {
            Oval(x, 0, 40, 3 + RandomBelow(4), rock);
            for (int i = -1; i <= 1; i++) {
                Shard(x + 2 * i, 1, 6 + RandomBelow(11), i * 4, warm);
            }
        }
    }
    for (tile = 0; tile < 16; tile++) {
        Oval(32, 4, 30, 4, warm ? 0x4e2a38 : 0x282447);
        for (int i = -2; i <= 2; i++) {
            if (i != 0 && RandomBelow(4) == 0) {
                continue;
            }
            Shard(32 + i * 6, 6, 35 - abs(i) * 8 + RandomBelow(21), i * 6 + RandomBelow(6) - 3, warm);
        }
        for (int j = 0; j < 8; j++) {
            Oval(11 + RandomBelow(43), 6, 6, 2 + RandomBelow(4), warm ? 0x975151 : 0x41417c);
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
    Gradient(plain ? 0xffdb94 : 0xffe6c1, plain ? 0x58abdc : 0x5291d0, 45);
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
    Oval(1200, 29, 14, 14, 0xffdd8d);
    Oval(1200, 29, 11, 11, 0xfff6bf);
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
    Gradient(0xbaeff8, 0x348acf, 46);
    for (int x = 0; x < WIDTH; x += 48 + RandomBelow(70)) {
        int y = 22 + RandomBelow(32);
        Box(x, y, 43, 3, 0xd3f4fd);
        Oval(x + 14, y + 4, 10, 4, 0xfffaf0);
        Oval(x + 25, y + 5, 8, 8, 0xfffaf0);
        Box(x + 4, y + 2, 33, 3, 0xfffaf0);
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

int ArenaScenery_Load(int field)
{
    static int loaded;
    if (field == loaded) {
        return loaded;
    }
    if ((field < 2 || field > 7) && field != 9 && field != 10
        && field != 16 && field != 19 && field != 37) {
        return 0;
    }
    pixels = calloc(WIDTH * (SKY + TILE), 4);
    if (!pixels) {
        return 0;
    }
    seed = 0x37b0ac91u + field;
    tile = -1;
    switch (field) {
    case 2:
    case 3:
        Town(field == 3);
        break;
    case 4:
    case 5:
    case 37:
        Cave(field == 5);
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
