// The room: one ray a column, textured walls, drawn two columns (one byte) at
// a time. All integers: distances are 1/4096 of a tile.
#pragma GCC optimize("O2")
#include "Common.h"
#include "Art.h"
#include <string.h>

// The sites, a row a word, two bits a tile (0: open; 1 rock, 2 metal, 3 crates), its first tile lowest.
static const uint32_t MAPS[SITES][16] = {
    { 0x55555555, 0x40008001, 0x40008001, 0x414083C1, 0x414003C1, 0x40000001, 0x40028001, 0x40C28229, 0x40C00201, 0x40000201, 0x41400A01, 0x40430001, 0x40430041, 0x40000041, 0x40000001, 0x55555555 },
    { 0xAAAAAAAA, 0x80008002, 0x83F083C2, 0x800003C2, 0x80800002, 0x80800002, 0x80AA082A, 0x80000802, 0xAA0F0802, 0x800F0002, 0x80000082, 0x830C2A82, 0x830C0002, 0x80000F02, 0x80200F02, 0xAAAAAAAA },
    { 0xFFFFFFFF, 0xC0000003, 0xCF3C3CF3, 0xCC0C3033, 0xC0000003, 0xC0000003, 0xCC0C3033, 0xCF3C3CF3, 0xC0028003, 0xC3C280F3, 0xC3000033, 0xC003C003, 0xC303C033, 0xC3C000F3, 0xC0000003, 0xFFFFFFFF },
    { 0x55555555, 0x40000001, 0x42082081, 0x40000001, 0x42082081, 0x40000001, 0x40000001, 0x55055055, 0x40000001, 0x430C30C1, 0x40000001, 0x40F00F01, 0x40000001, 0x4203C081, 0x40000001, 0x55555555 },
};
static const uint32_t *site = MAPS[0];         // where you are
void setMap(int n) { site = MAPS[n]; }
int32_t px, py;
uint16_t pa;
uint16_t colD[128];
static uint8_t colT[128];                   // (texture * 3 + shade) * 16 + texture column

int sin14(uint16_t a) {
    int i = a >> 8, f = a & 255;
    return SINT[i] + ((SINT[i + 1] - SINT[i]) * f >> 8);
}
int mapAt(int x, int y) { return (unsigned)x < 16 && (unsigned)y < 16 ? (int)(site[y] >> x * 2 & 3) : 1; }

void castWalls() {
    int ca = cos14(pa), sa = sin14(pa);
    // The view plane is 0.7 wide each way: a ray is (ca, sa) + k * (-sa, ca).
    int32_t rx = (ca << 8) + sa * 178, ry = (sa << 8) - ca * 178;   // Q22, k = -127.5/128 or so
    int32_t ix = -(sa * 179) / 64, iy = (ca * 179) / 64;
    for (int c = 0; c < 128; c++, rx += ix, ry += iy) {
        int dx = rx >> 8, dy = ry >> 8, adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
        int32_t ax = adx < 260 ? 1 << 18 : (1 << 26) / adx, ay = ady < 260 ? 1 << 18 : (1 << 26) / ady;
        int mx = px >> 12, my = py >> 12, fx = px & 4095, fy = py & 4095, sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
        int32_t tx = (dx < 0 ? fx : 4096 - fx) * (ax >> 4) >> 8, ty = (dy < 0 ? fy : 4096 - fy) * (ay >> 4) >> 8;
        int side = 0, t = 0;
        uint32_t row = site[my];
        mx *= 2; sx *= 2;
        for (int i = 0; i < 40; i++) {
            if (tx < ty) { tx += ax; mx += sx; side = 0; } else { ty += ay; my += sy; row = site[my]; side = 1; }
            int w = row >> mx & 3;
            if (w) { t = w - 1; break; }
        }
        int32_t d = side ? ty - ay : tx - ax;
        if (d < 330) d = 330;
        if (d > 65535) d = 65535;
        int32_t at = side ? px + ((dx >> 2) * (d >> 2) >> 10) : py + ((dy >> 2) * (d >> 2) >> 10);
        int shade = side + (d > 5 * 4096);
        colD[c] = (uint16_t)d; colT[c] = (uint8_t)((t * 3 + shade) * 16 + (at >> 8 & 15));
    }
}

struct Strip { int y0, y1; int32_t v, dv; uint8_t t[16]; };
static inline void strip(int c, Strip &s) {
    int32_t d = colD[c], h = 5767168 / d;                      // 88 pixels at one tile, in 1/16
    int top = 800 - (h * 143 >> 8);
    s.y0 = (top + 15) >> 4; s.y1 = (top + h + 15) >> 4; s.dv = d * 745 >> 8;
    if (s.y0 < 0) s.y0 = 0;
    if (s.y1 > VH) s.y1 = VH;
    s.v = ((s.y0 << 4) - top) * (s.dv >> 4);
    const uint8_t *in = SHADE[colT[c] >> 4];
    const uint32_t *w = TEX[(colT[c] >> 4) / 3 * 16 + (colT[c] & 15)];
    uint32_t a = w[0], b = w[1];
    for (int i = 0; i < 8; i++, a >>= 4, b >>= 4) { s.t[i] = in[a & 15]; s.t[i + 8] = in[b & 15]; }
}
static inline uint8_t backdrop(int y, int ridge, int odd) {
    if (y < HZ) return y >= ridge ? (y < ridge + 4 ? 6 : 5) : y < 14 ? 1 : y < 24 ? 1 + ((y ^ odd) & 1) : 2;
    return y < HZ + 8 ? 3 : y < HZ + 20 ? 3 + ((y ^ odd) & 1) : 4;
}

RAMFUNC(wallPair) static void wallPair(uint8_t *p, int n, Strip &a, Strip &b) {
    const uint8_t *ta = a.t, *tb = b.t;
    int32_t va = a.v, vb = b.v, da = a.dv, db = b.dv;
    for (; n > 0; n--, p += 64, va += da, vb += db) *p = (uint8_t)(ta[va >> 16 & 15] | tb[vb >> 16 & 15] << 4);
    a.v = va; b.v = vb;
}
RAMFUNC(backRun) static void backRun(uint8_t *p, int y, int y1) { for (p += y * 64; y < y1; y++, p += 64) *p = BACK[y]; }

void drawWalls() {
    for (int c = 0; c < 128; c += 2) {
        Strip a, b;
        strip(c, a); strip(c + 1, b);
        uint8_t *p = gfx_fb + (c >> 1);
        int top = a.y0 < b.y0 ? a.y0 : b.y0, in = a.y0 > b.y0 ? a.y0 : b.y0;
        int out = a.y1 < b.y1 ? a.y1 : b.y1, bot = a.y1 > b.y1 ? a.y1 : b.y1;
        int sky = (pa >> 7) + c;
        int ridge = 38 + (sin14((uint16_t)(sky * 512)) * 5 + sin14((uint16_t)(sky * 1280)) * 3 >> 14);
        backRun(p, 0, top < ridge ? top : ridge);
        for (int y = ridge; y < top && y < HZ; y++) p[y * 64] = y < ridge + 4 ? 0x66 : 0x55;
        for (int y = top; y < in && y < VH; y++) {             // one wall starts before the other
            uint8_t A, B;
            if (y >= a.y0) { A = a.t[a.v >> 16 & 15]; a.v += a.dv; } else A = backdrop(y, ridge, 0);
            if (y >= b.y0) { B = b.t[b.v >> 16 & 15]; b.v += b.dv; } else B = backdrop(y, ridge, 1);
            p[y * 64] = (uint8_t)(A | B << 4);
        }
        wallPair(p + in * 64, out - in, a, b);
        for (int y = out > in ? out : in; y < bot; y++) {
            uint8_t A, B;
            if (y < a.y1) { A = a.t[a.v >> 16 & 15]; a.v += a.dv; } else A = backdrop(y, 99, 0);
            if (y < b.y1) { B = b.t[b.v >> 16 & 15]; b.v += b.dv; } else B = backdrop(y, 99, 1);
            p[y * 64] = (uint8_t)(A | B << 4);
        }
        backRun(p, bot, VH);
    }
}

bool project(int32_t x, int32_t y, int &sx, int &z) {
    int ca = cos14(pa), sa = sin14(pa), dx = (x - px) >> 2, dy = (y - py) >> 2;
    z = (dx * ca + dy * sa) >> 12;
    int side = (dy * ca - dx * sa) >> 12;
    if (z < 900) return false;
    sx = 64 + side * 91 / z;
    return sx > -80 && sx < 208;
}

static uint8_t way[64];                     // two bits a tile
__attribute__((optimize("Os"))) void flow(int a, int b) {
    uint8_t *seen = gfx_chunkScratch(), *q = seen + 256;
    memset(seen, 0, 256);
    int head = 0, tail = 0;
    q[tail++] = (uint8_t)a; seen[a] = 1;
    if (!seen[b]) { q[tail++] = (uint8_t)b; seen[b] = 1; }
    static const int8_t D[4] = { 1, -1, 16, -16 };
    while (head < tail) {
        int c = q[head++];
        for (int k = 0; k < 4; k++) {
            int d = c - D[k];                               // from d, going k's way leads to c
            if (seen[d] || (site[d >> 4] >> (d & 15) * 2 & 3)) continue;
            seen[d] = 1;
            way[d >> 2] = (uint8_t)((way[d >> 2] & ~(3 << (d & 3) * 2)) | k << (d & 3) * 2);
            q[tail++] = (uint8_t)d;
        }
    }
}
int wayFrom(int x, int y) { int d = (y & 15) * 16 + (x & 15); return way[d >> 2] >> (d & 3) * 2 & 3; }

static const uint8_t LUM[16] = { 0, 1, 4, 1, 2, 1, 3, 4, 5, 4, 3, 3, 4, 3, 3, 1 };
static const uint8_t TINT[6][6] = { { 0, 0, 0, 0, 0, 0 }, { 5, 5, 13, 13, 7, 12 }, { 1, 10, 10, 2, 8, 8 },
                                    { 1, 1, 10, 10, 2, 8 }, { 1, 1, 9, 9, 12, 8 }, { 0, 1, 10, 12, 12, 8 } };
RAMFUNC(mobCol) static void mobCol(uint8_t *p, int n, const uint8_t *s, int32_t v, int32_t dv, const uint8_t *map, int odd) {
    for (; n > 0; n--, p += 64, v += dv) {
        uint8_t c = s[v >> 16];
        if (c == 1) continue;
        c = map[c];
        *p = odd ? (uint8_t)((*p & 0x0F) | c << 4) : (uint8_t)((*p & 0xF0) | c);
    }
}
static const uint8_t SIZE[6] = { 154, 154, 243, 132, 255, 176 };              // of a tile's 88 pixels, in 1/256
void drawMob(int k, int sx, int z, int el, bool hurt, uint32_t t) {
    int h = 360448 / z, floorY = HZ + (h * 113 >> 8), sh = h * SIZE[k] >> 8, sw = sh * 16 / 19;
    if (sh < 2) return;
    if (k != 1 && (t & 16)) floorY -= h / 48;                  // a waddle
    if (k == 1) floorY -= (h * 46 >> 8) + (sin14((uint16_t)(t * 640)) * h >> 19);
    uint8_t dye[16];
    for (int i = 0; i < 16; i++) {
        dye[i] = el ? TINT[el == 2 && (t & 8) ? 5 : el][LUM[i]] : (uint8_t)i;
        if (hurt && (!el || LUM[i] > 2)) dye[i] = 8;
    }
    int x0 = sx - sw / 2, y0 = floorY - sh;
    uint8_t col[20]; int was = -1;
    int32_t dv = (19 << 16) / sh, du = (16 << 16) / sw;
    int from = y0 < 0 ? 0 : y0, to = floorY > VH ? VH : floorY;
    for (int x = x0 < 0 ? 0 : x0; x < x0 + sw && x < 128; x++) {
        if (colD[x] < z) continue;
        int u = (x - x0) * du >> 16;
        if (u > 7) u = 15 - u;
        if (u != was) { was = u; for (int i = 0; i < 20; i++) col[i] = SPR[k][u][i >> 1] >> (i & 1) * 4 & 15; }
        mobCol(gfx_fb + from * 64 + (x >> 1), to - from, col, (from - y0) * dv, dv, dye, x & 1);
    }
    if (!el) return;
    for (int i = -3; i < 4; i++) {                             // flames, ice, sparks or drips
        int x = sx + i * sh / 7, f = sin14((uint16_t)(t * 1700 + i * 9000));
        if ((unsigned)x > 125 || colD[x] < z) continue;
        int H = el == 1 ? sh / 4 + (sh * (f < 0 ? -f : f) >> 16) : el == 3 ? sh * (3 + (i * 5 + 20) % 4) / 16 : sh / 3;
        int w = 1 + sh / 22;
        if (el == 1 || el == 3) for (int j = -w; j <= w; j++) {
            int q = H * (w + 1 - (j < 0 ? -j : j)) / (w + 1);
            if (floorY >= VH) q -= floorY - VH + 1;
            int y = floorY >= VH ? VH - 1 : floorY;
            gfx_vline(x + j, y - q, q, el == 1 ? (j ? 13 : 12) : j < 0 ? 8 : j ? 10 : 2);
            if (el == 1) gfx_vline(x + j, y - q / 2, q / 2, j ? 12 : 8);
        } else if (el == 4) {
            int y = y0 + (int)((t + i * 17 + 99) % (sh + 1));
            if (y < VH - 3) gfx_fillRect(x, y, w, w * 2, 9);
        } else if ((t + i & 3) == 0) {
            int y = y0 + sh / 4;
            for (int j = 0; j < 4 && y < VH - 12; j++) { int X = x + fx::rndRange(-5, 6); gfx_line(x, y, X, y + sh / 8, j & 1 ? 8 : 2); x = X; y += sh / 8; }
        }
    }
}
