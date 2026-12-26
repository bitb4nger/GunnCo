// The guns: boxes and tubes, turned and lit live in integers, then drawn a
// line at a time with a depth buffer one line tall (a whole one wouldn't fit).
#pragma GCC optimize("O2")
#include "Common.h"
#include <string.h>
#define SMALLER __attribute__((optimize("Os")))       // not in a tight loop

struct Face {
    int32_t xl, xr;                 // the left and right edges, in 1/4096 pixel
    int32_t w, gx, gy;              // 1/depth at x = 0 on the current line, and how it changes
    int16_t sl, sr;                 // the edges' slopes, 1/128 pixel a line
    uint32_t v : 9, n : 4, il : 3, ir : 3, y0 : 7;      // its corners in the pool, how many; the edges' next corner; the first line
    uint8_t nl, nr, y1, col;        // the lines the edges last to; the last line; two colours, dithered
};
static_assert(sizeof(Face) == 32, "every byte of a face is 90 bytes of RAM");
static const int MAXF = 90, POOL = 386;
static Face face[MAXF];
static struct { int16_t x, y; } pool[POOL];     // 1/16 pixels
static uint8_t order[MAXF];
uint16_t gunFaces;
static uint16_t used;
static int16_t tipX, tipY_;
#if CHGAME_DEBUG
uint16_t mostFaces, mostCorners, lost;
#endif

static int32_t M[9];                // the turn and the model's stretch, 1/16384
static int32_t OX, OY, OZ;
struct V { int32_t x, y, z; };
static inline V turnV(int x, int y, int z) {
    return { (M[0] * x + M[1] * y + M[2] * z) >> 14, (M[3] * x + M[4] * y + M[5] * z) >> 14, (M[6] * x + M[7] * y + M[8] * z) >> 14 };
}
struct P2 { int32_t x, y, w; };
static inline int clampQ(int v) { return v < -3000 ? -3000 : v > 5000 ? 5000 : v; }
static inline P2 projectV(const V &v) {
    int z = v.z < 48 ? 48 : v.z;
    int k = (1 << 22) / z;                                  // one divide for all three
    return { clampQ(1016 + (int)((int64_t)v.x * 1344 * k >> 22)), clampQ(HZ * 16 - (int)((int64_t)v.y * 1344 * k >> 22)), k };
}

static void edge(Face &f, bool left, int y) {               // the edge that crosses line y
    int i = left ? f.il : f.ir, step = left ? f.n - 1 : 1;
    int Y = y * 16 + 8;
    for (int guard = 0; guard < f.n; guard++) {
        int j = (i + step) % f.n;
        int x0 = pool[f.v + i].x, y0 = pool[f.v + i].y, x1 = pool[f.v + j].x, y1 = pool[f.v + j].y;
        if (y1 > Y && y1 > y0) {
            int32_t s = (x1 - x0) * 4096 / (y1 - y0), x = (x0 << 8) + (s >> 4) * (Y - y0);
            if (s > 1000000) s = 1000000;
            if (s < -1000000) s = -1000000;
            int last = (y1 + 7) >> 4;                       // the first line past it
            if (last > 255) last = 255;
            if (left) { f.xl = x; f.sl = (int16_t)(s >> 5); f.il = (unsigned)j & 7; f.nl = (uint8_t)last; }
            else { f.xr = x; f.sr = (int16_t)(s >> 5); f.ir = (unsigned)j & 7; f.nr = (uint8_t)last; }
            return;
        }
        i = j;
    }
    if (left) f.nl = 255; else f.nr = 255;
}

// n * 256 / d in 32 bits (a 64-bit divide is a kilobyte of code), at most
// 1 << 24 either way: a face seen edge on has no use for more.
static int32_t ratio(int32_t n, int32_t d) {
    int32_t q = n / d, r = n % d;
    if (q >= 65536) return 1 << 24;
    if (q <= -65536) return -(1 << 24);
    return q * 256 + (d < (1 << 23) && d > -(1 << 23) ? r * 256 / d : r / (d >> 8));
}

static void addFace(const P2 *p, const uint8_t *ix, int n, const V &nrm, const V &on, uint16_t ramp, int lit) {
    if ((nrm.x >> 4) * (on.x >> 2) + (nrm.y >> 4) * (on.y >> 2) + (nrm.z >> 4) * (on.z >> 2) >= 0) return;    // faces away
    int ymin = 1 << 20, ymax = -(1 << 20), xmin = ymin, xmax = ymax, top = 0;
    for (int i = 0; i < n; i++) {
        const P2 &q = p[ix[i]];
        if (q.y < ymin) { ymin = q.y; top = i; }
        if (q.y > ymax) ymax = q.y;
        if (q.x < xmin) xmin = q.x;
        if (q.x > xmax) xmax = q.x;
    }
    int y0 = (ymin + 7) >> 4, y1 = (ymax + 7) >> 4;
    if (y0 < 0) y0 = 0;
    if (y1 > VH) y1 = VH;
    if (y0 >= y1 || xmax < 0 || xmin >= 2048) return;
    const P2 &a = p[ix[0]], &b = p[ix[n / 3 ? n / 3 : 1]], &c = p[ix[n > 4 ? 2 * n / 3 : 2]];
    if (gunFaces >= MAXF || used + n > POOL) {
#if CHGAME_DEBUG
        lost++;
#endif
        return;
    }
    int32_t bx = b.x - a.x, by = b.y - a.y, cx = c.x - a.x, cy = c.y - a.y, de = bx * cy - cx * by;
    if (de > -40 && de < 40) return;
    Face &f = face[gunFaces];
    f.gx = ratio((b.w - a.w) * cy - (c.w - a.w) * by, de);     // 1/16 a pixel...
    f.gy = ratio((c.w - a.w) * bx - (b.w - a.w) * cx, de);
    f.w = (a.w << 4) + (int32_t)((int64_t)f.gx * (8 - a.x) + (int64_t)f.gy * (y0 * 16 + 8 - a.y) >> 4);   // ...so w is <<4
    f.v = used; f.n = (unsigned)n & 15; f.il = f.ir = (unsigned)top & 7; f.y0 = (unsigned)y0 & 127; f.y1 = (uint8_t)y1; f.nl = f.nr = 0;
    for (int i = 0; i < n; i++) { pool[used].x = (int16_t)p[ix[i]].x; pool[used++].y = (int16_t)p[ix[i]].y; }
    if (de < 0) for (int i = 0, j = n - 1; i < j; i++, j--) { auto t = pool[f.v + i]; pool[f.v + i] = pool[f.v + j]; pool[f.v + j] = t; }
    if (de < 0) f.il = f.ir = (unsigned)(n - 1 - top) & 7;
    edge(f, true, y0); edge(f, false, y0);
    // Light from the upper left, in half steps along the part's four colours.
    int l = (nrm.x * -6881 + nrm.y * 13107 + nrm.z * -7045) >> 14;      // -16384..16384
    l = ((l + 16384) * 3 >> 14) + lit;                                  // 0..6
    l = l < 0 ? 0 : l > 6 ? 6 : l;
    int hi = (l + 1) >> 1;
    f.col = (uint8_t)((ramp >> (4 * (l >> 1)) & 15) | (ramp >> (4 * (hi > 3 ? 3 : hi)) & 15) << 4);
    // In order of their first line.
    int i = gunFaces++;
    for (; i && face[order[i - 1]].y0 > y0; i--) order[i] = order[i - 1];
    order[i] = (uint8_t)(gunFaces - 1);
}

static V ex, ey, ez;                // the turn alone: which way things face
static const Pose *P;
static const uint16_t BODY[6] = { 0x8EF0, 0x8765, 0x8211, 0x8743, 0x87D5, 0x82A1 }, TRIM[5] = { 0x88EF, 0x8991, 0x2AA1, 0x8BB5, 0x8CC6 };
static const uint16_t STEEL = 0x8EF0, DARK = 0xEF00, TIMBER = 0x7433, HAZARD = 0x8CC6, HOLE = 0, SHELL = 0xCDD5, BLOOD = 0x8DD0, CASH = 0x8990, BONE = 0x88CE;
static uint16_t body, trim, glow;

#define Q(v) ((int)((v) * 16 + ((v) < 0 ? -.5f : .5f)))     // 1/16 units, worked out by the compiler
static V place(int x, int y, int z, Tag t) {
    const Move &m = P->tag[t];
    V c = turnV(x + m.x, y + m.y, z + m.z);
    return { c.x + OX, c.y + OY, c.z + OZ };
}
SMALLER static void boxAt(int x, int y, int z, int w, int h, int l, uint16_t ramp, Tag t = FIXED) {
    static const uint8_t SIDE[6][4] = { { 0, 2, 6, 4 }, { 1, 3, 7, 5 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 1, 3, 2 }, { 4, 5, 7, 6 } };
    V c = place(x, y, z, t), A = turnV(w / 2, 0, 0), B = turnV(0, h / 2, 0), C = turnV(0, 0, l / 2);
    P2 s[8];
    for (int k = 0; k < 8; k++) {
        int u = k & 1 ? 1 : -1, v = k & 2 ? 1 : -1, d = k & 4 ? 1 : -1;
        s[k] = projectV({ c.x + u * A.x + v * B.x + d * C.x, c.y + u * A.y + v * B.y + d * C.y, c.z + u * A.z + v * B.z + d * C.z });
    }
    for (int k = 0; k < 6; k++) {
        const V &e = k < 2 ? ex : k < 4 ? ey : ez, &h2 = k < 2 ? A : k < 4 ? B : C;
        int sg = k & 1 ? 1 : -1;
        addFace(s, SIDE[k], 4, { e.x * sg, e.y * sg, e.z * sg }, { c.x + h2.x * sg, c.y + h2.y * sg, c.z + h2.z * sg }, ramp, P->lit);
    }
}
static void tubeAt(int x, int y, int z, int r, int r2, int l, uint16_t ramp, Tag t = FIXED) {
    int n = r > 40 ? 8 : r > 20 ? 6 : 4;
    V c = place(x, y, z, t), C = turnV(0, 0, l / 2);
    P2 s[16];
    uint16_t st = (uint16_t)(65536 / n), rot = P->tag[t].rot, a = (uint16_t)(st / 2 + rot);
    for (int k = 0; k < n; k++, a += st) {
        int cs = cos14(a), sn = sin14(a);
        V d = turnV(cs, sn, 0);
        s[k] = projectV({ c.x - C.x + (d.x * r >> 14), c.y - C.y + (d.y * r >> 14), c.z - C.z + (d.z * r >> 14) });
        s[k + n] = projectV({ c.x + C.x + (d.x * r2 >> 14), c.y + C.y + (d.y * r2 >> 14), c.z + C.z + (d.z * r2 >> 14) });
    }
    a = (uint16_t)(st + rot);
    int in = (r + r2) / 2 * (n == 4 ? 181 : n == 6 ? 222 : 236) >> 8;       // the flats' distance from the middle
    for (int k = 0; k < n; k++, a += st) {
        int cs = cos14(a), sn = sin14(a);
        V d = { (ex.x * cs + ey.x * sn) >> 14, (ex.y * cs + ey.y * sn) >> 14, (ex.z * cs + ey.z * sn) >> 14 };
        uint8_t ix[4] = { (uint8_t)k, (uint8_t)((k + 1) % n), (uint8_t)(n + (k + 1) % n), (uint8_t)(n + k) };
        V m = turnV(cs, sn, 0);
        addFace(s, ix, 4, d, { c.x + (m.x * in >> 14), c.y + (m.y * in >> 14), c.z + (m.z * in >> 14) }, ramp, P->lit);
    }
    uint8_t ix[8];
    for (int k = 0; k < n; k++) ix[k] = (uint8_t)k;
    addFace(s, ix, n, { -ez.x, -ez.y, -ez.z }, { c.x - C.x, c.y - C.y, c.z - C.z }, ramp, P->lit);
    for (int k = 0; k < n; k++) ix[k] = (uint8_t)(k + n);
    addFace(s, ix, n, ez, { c.x + C.x, c.y + C.y, c.z + C.z }, ramp, P->lit);
}

// The parts, as a table: ten bytes each, in 1/16 units.
enum When : uint8_t { ANY, WHOLE, SCOPED, BIG, SMALL, ELEM, NOELEM, ONE, TWO, Q1, Q2, Q3, SPLITS, PLAINQ, C0, C1, C2, S0, S1, K1, K2, K3, MIRROR = 64 };     // K2: not on legendaries, whose own part goes there
enum Ink : uint8_t { iBODY, iTRIM, iGLOW, iSTEEL, iDARK, iTIMBER, iHAZARD, iHOLE, iSHELL, iBLOOD, iCASH, iBONE };
struct Part { uint8_t kind; int8_t x; uint8_t w, h; int16_t z : 11; uint16_t var : 5; int16_t y : 9; uint16_t when : 7; uint16_t l; };      // kind: a box? its tag, its ink
// What a roll does to a part (longer barrels, bigger magazines), and how many there are.
struct Vary { uint8_t zq, lq, ym, hm, n, dz; };
static const Vary VARY[] = { { 0, 0, 0, 0, 1, 0 },
    { 10, 19, 0, 0, 1, 0 }, { 10, 16, 0, 0, 1, 0 }, { 19, 0, 0, 0, 1, 0 }, { 0, 0, 11, 26, 1, 0 }, { 0, 0, 22, 0, 1, 0 },     // 1-5
    { 13, 32, 0, 0, 1, 0 }, { 0, 0, 10, 16, 1, 0 }, { 0, 0, 16, 0, 1, 0 }, { 16, 32, 0, 0, 1, 0 }, { 32, 0, 0, 0, 1, 0 },     // 6-10
    { 8, 16, 0, 0, 1, 0 }, { 16, 0, 0, 0, 1, 0 }, { 0, 0, 0, 0, 2, 70 }, { 0, 0, 0, 0, 4, 37 }, { 0, 0, 0, 0, 2, 58 },        // 11-15
    { 0, 0, 0, 0, 4, 30 }, { 0, 0, 0, 0, 2, 160 }, { 0, 0, 0, 0, 2, 56 }, { 0, 0, 14, 28, 1, 0 } };                              // 16-19
#define K(box, ink, tag) (uint8_t)((box) << 7 | (tag) << 4 | (ink))
#define RB(c, v, x, y, z, w, h, l, ink, tag) { K(1, ink, tag), x, w, h, z, v, y, (c), l }
#define RT(c, v, x, y, z, r, r2, l, ink, tag) { K(0, ink, tag), x, r, r2, z, v, y, (c), l }
#define B(c, x, y, z, w, h, l, ink, tag) RB(c, 0, Q(x), Q(y), Q(z), Q(w), Q(h), Q(l), ink, tag)
#define T(c, x, y, z, r, l, ink, tag) RT(c, 0, Q(x), Q(y), Q(z), Q(r), Q(r), Q(l), ink, tag)
static const Part PART[] = {
    // Pistol.
    B(ANY, 0, .2, 4, 2.6, 2, 9, iBODY, FIXED), B(ANY, 0, 2.3, 4.6, 2.9, 2.4, 11, iSTEEL, SLIDE), B(ANY, 0, 2.5, .2, 3, 1.6, 1.2, iDARK, SLIDE), B(ANY, 0, 2.4, 6, 3, .7, 5, iTRIM, SLIDE),
    RT(ANY, 1, 0, Q(2.3), Q(10.8), 15, 15, Q(2.4), iDARK, FIXED),
    B(ANY, 0, -3.6, -.4, 2.2, 6.4, 3.4, iDARK, FIXED), B(ANY, 0, -3.6, -.4, 2.5, 3.6, 2, iBODY, FIXED), RB(ANY, 19, 0, Q(-7.2), Q(-.4), 40, Q(1.2), Q(3.8), iTRIM, MAG),
    B(ANY, 0, -1.6, 3.6, .6, .6, 3.4, iSTEEL, FIXED), B(ANY, 0, 3.9, 9.4, .5, .8, .7, iTRIM, SLIDE),
    B(SCOPED, 0, 4.4, 2.5, 1.8, 1.8, 2.6, iGLOW, SLIDE), T(ELEM, 0, -.9, 8, 1, 4, iGLOW, FIXED),
    RB(K1, 3, 0, Q(2.3), 214, 58, 52, 44, iBODY, FIXED), RB(K1, 3, 0, Q(2.3), 214, 62, 20, 12, iTRIM, FIXED), RB(K2, 3, 0, 4, 232, 9, 24, 150, iSTEEL, FIXED),
    T(K3, 0, 1.6, 4, 2.7, 5, iSTEEL, FIXED), T(K3, 0, 1.6, 4, 2.9, 1, iTRIM, FIXED),
#define END0 17
    // SMG.
    B(ANY, 0, 1.2, 3, 3.6, 4.2, 13, iBODY, FIXED), B(ANY, 0, 3.6, 3, 2, .9, 12, iSTEEL, FIXED), RT(ANY, 2, 0, Q(1.6), 192, 32, 32, 112, iDARK, FIXED),
    RT(ANY, 13, 0, Q(1.6), Q(10.2), 37, 37, 11, iSTEEL, FIXED), RT(ANY, 0, 0, Q(1.6), Q(10.2) + 35, 37, 37, 11, iTRIM, FIXED), RT(Q1, 0, 0, Q(1.6), Q(10.2) + 105, 37, 37, 11, iTRIM, FIXED),
    RT(Q2, 0, 0, Q(1.6), Q(10.2) + 140, 37, 37, 11, iSTEEL, FIXED), RT(Q3, 0, 0, Q(1.6), Q(10.2) + 175, 37, 37, 11, iTRIM, FIXED),
    RT(ANY, 3, 0, Q(1.6), 272, 16, 16, 64, iSTEEL, FIXED),
    B(ANY, 0, -3.6, -1.5, 2.1, 5.6, 3, iDARK, FIXED), RB(ANY, 4, 0, Q(-4.6), 80, 30, Q(7.4), 48, iSTEEL, MAG), RB(ANY, 5, 0, -128, 80, 35, 16, 54, iTRIM, MAG),
    B(ANY, -1.95, 1.5, 3, .3, 1, 8, iTRIM, FIXED), B(ANY, 1.6, 4, 0, 1.8, 1, 1.4, iSTEEL, SLIDE), B(WHOLE, 0, 1, -7, 1.2, 2.6, 7, iSTEEL, FIXED),
    T(S1, 0, 5.4, 3, 1.3, 4, iDARK, FIXED), T(ELEM, 0, -1.4, 11.5, 1.2, 5, iGLOW, FIXED),
    B(BIG, 0, 5.8, 3, 3.4, 3, 2.4, iDARK, FIXED), B(BIG, 0, 6, 1.7, 2.4, 1.8, .3, iGLOW, FIXED),
    B(K1, 0, -2.4, 13, 1.8, 5.4, 2.2, iBODY, FIXED), B(K1, 0, -5.4, 13, 2.3, 1, 2.8, iTRIM, FIXED),
    B(K2, -5, 1.4, 6, 7, 1.8, 2.8, iSTEEL, MAG), B(K2, -7.9, 1.4, 6, 1.2, 2.2, 3.2, iTRIM, MAG),
    B(K3, 0, 5, 10, 7.5, 1.6, 6.5, iDARK, FIXED), B(K3, 0, 6, 10, 3, .8, 3, iTRIM, FIXED),
#define END1 (END0 + 25)
    // Rifle.
    B(ANY, 0, 1.2, 3, 3.2, 4.4, 14, iBODY, FIXED), B(ANY, 0, 1.4, 14, 3.4, 3.4, 10, iTIMBER, FIXED), RB(ANY, 14, 0, Q(1.4), Q(10.6), 59, 26, 16, iDARK, FIXED),
    RT(ANY, 6, 0, Q(1.8), 368, 15, 15, 160, iSTEEL, FIXED),
    B(ANY, 0, -3.8, -1.6, 2.1, 5.6, 3, iDARK, FIXED), B(ANY, 0, -3, 6, 1.9, 4.6, 3.2, iSTEEL, MAG), RB(ANY, 7, 0, Q(-6.4), 112, 30, 64, 51, iSTEEL, MAG),
    RB(ANY, 8, 0, Q(-8.6), Q(7.4), 35, 16, 56, iTRIM, MAG), B(ANY, -1.75, 1.8, 3, .3, 1, 10, iTRIM, FIXED),
    B(WHOLE, 0, .2, -9, 2.2, 3.6, 10, iBODY, FIXED), B(WHOLE, 0, -.6, -13.6, 2.6, 6, 1.4, iDARK, FIXED),
    T(BIG, 0, 5, 4, 1.7, 9, iDARK, FIXED), T(BIG, 0, 5, 8.6, 2, .6, iGLOW, FIXED), T(SMALL, 0, 5, 4, 1.3, 5, iDARK, FIXED), T(SMALL, 0, 5, 6.6, 1.4, .6, iGLOW, FIXED),
    B(ANY, 0, 3.7, 4, 1, 1.4, 2, iSTEEL, FIXED), B(ELEM, 0, 3.4, 14, 1.2, .9, 9, iGLOW, FIXED),
    RB(K1, 10, 0, 4, 470, 9, 26, 170, iSTEEL, FIXED), B(K2, -3.6, 1, 6, 3.4, 5, 5, iHAZARD, FIXED), B(K2, -3.6, 3.7, 6, 3.7, .7, 5.4, iDARK, FIXED),
    T(K3, 0, -1.6, 17, 2.1, 12, iSTEEL, FIXED), T(K3, 0, -1.6, 23, 2.4, 2, iTRIM, FIXED), RT(K3, 0, 0, Q(-1.6), 385, 28, 28, 0, iHOLE, FIXED),
#define END2 (END1 + 23)
    // Shotgun.
    B(ANY, 0, 1, 2, 3.8, 4.6, 11, iBODY, FIXED),
    RT(ONE, 1, 0, Q(2.4), 272, 28, 28, 320, iSTEEL, FIXED), RT(ONE, 3, 0, Q(2.4), Q(26.6), 34, 34, 26, iTRIM, FIXED), RT(ONE, 3, 0, Q(2.4), 440, 22, 22, 5, iHOLE, FIXED),
    RT(TWO | MIRROR, 1, 27, Q(2.4), 272, 28, 28, 320, iSTEEL, FIXED), RT(TWO | MIRROR, 3, 27, Q(2.4), Q(26.6), 34, 34, 26, iTRIM, FIXED), RT(TWO | MIRROR, 3, 27, Q(2.4), 440, 22, 22, 5, iHOLE, FIXED),
    T(ANY, 0, -.8, 15, 1.3, 15, iDARK, FIXED), RB(ONE, 0, 0, -16, 240, 67, 54, 128, iTIMBER, PUMP), RB(TWO, 0, 0, -16, 240, 90, 54, 128, iTIMBER, PUMP),
    RB(ONE, 15, 0, -16, Q(13.2), 72, 42, 12, iDARK, PUMP), RB(TWO, 15, 0, -16, Q(13.2), 94, 42, 12, iDARK, PUMP),
    B(ANY, 0, -3.6, -2, 2.2, 5.4, 3.2, iTIMBER, FIXED), B(WHOLE, 0, -.4, -10, 2.4, 4, 11, iTIMBER, FIXED),
    RT(ANY, 16, Q(-2.3), Q(1.6), -16, 13, 13, 22, iSHELL, FIXED),
    B(ANY, 0, 3.6, 2, 1.2, .8, 9, iTRIM, FIXED), B(ELEM, 0, 4.6, 18, 1, 1, 12, iGLOW, FIXED), RT(C2, 0, 0, Q(-3), 100, 50, 50, 56, iSTEEL, FIXED), RT(C2, 0, 0, Q(-3), 100, 20, 20, 62, iTRIM, FIXED),
    B(S1, 0, 5.6, 7, 2.6, 2.4, 2.2, iDARK, FIXED), B(S1, 0, 5.8, 5.8, 1.7, 1.4, .3, iGLOW, FIXED),
    RT(BIG, 3, 0, Q(2.4), 456, 36, 74, 64, iTRIM, FIXED), RT(BIG, 3, 0, Q(2.4), 490, 60, 60, 0, iHOLE, FIXED), RB(K1, 3, 0, -4, 500, 9, 28, 150, iSTEEL, FIXED),
#define END3 (END2 + 24)
    // Sniper.
    B(ANY, 0, .6, 3, 3, 4, 15, iBODY, FIXED), B(ANY, 0, 0, 15, 2.6, 2.8, 14, iTIMBER, FIXED), B(ANY, 0, -1.6, 15, 2.8, .7, 14, iTRIM, FIXED),
    RT(ANY, 9, 0, Q(1.8), 528, 16, 16, 512, iSTEEL, FIXED), RT(ANY, 17, 0, Q(1.8), 432, 22, 22, 13, iTRIM, FIXED), RT(PLAINQ, 0, 0, Q(1.8), 512, 22, 22, 13, iDARK, FIXED),
    RB(C0, 10, 0, Q(1.8), Q(50.5), 74, 38, 58, iDARK, FIXED), RB(C0, 10, 0, Q(1.8), Q(49.6), 80, 16, 14, iSTEEL, FIXED),      // a brake,
    RT(C1, 10, 0, Q(1.8), 750, 37, 37, 176, iDARK, FIXED), RT(C1, 10, 0, Q(1.8), 676, 40, 40, 20, iTRIM, FIXED),              // a silencer
    RT(C2, 10, 0, Q(1.8), 800, 17, 60, 90, iTRIM, FIXED), RT(C2, 10, 0, Q(1.8), 847, 46, 46, 0, iHOLE, FIXED),               // or a trumpet
    T(S0, 0, 6, 4, 1.9, 13, iDARK, FIXED), T(S0, 0, 6, 11.6, 2.9, 4, iDARK, FIXED), T(S0, 0, 6, -3, 2.5, 3, iDARK, FIXED), T(S0, 0, 6, -4.55, 1.9, .2, iGLOW, FIXED), T(S0, 0, 6, 13.7, 2.3, .2, iGLOW, FIXED),
    B(S0, 0, 8.3, 4, 1.6, 1.4, 1.8, iTRIM, FIXED), 
    T(S1, 0, 5.8, 7, 1.4, 25, iSTEEL, FIXED), T(S1, 0, 5.8, -4.6, 1.9, 3, iTRIM, FIXED), T(S1, 0, 5.8, -6.2, 1.4, .2, iGLOW, FIXED), T(S1, 0, 5.8, 18, 1.9, 2, iTRIM, FIXED),      // a spyglass
    B(BIG, 0, 7, 4, 6, 4.4, 9, iDARK, FIXED), B(BIG, 0, 7, -.6, 4.8, 3.2, .3, iGLOW, FIXED), B(BIG, 2.2, 10.4, 6, .5, 3, .5, iTRIM, FIXED),      // a television
    B(ANY, 0, 4, 4, 1, 1.6, 6, iSTEEL, FIXED),
    T(ANY, 2.4, 1.8, 1, .7, 3, iSTEEL, BOLT), T(ANY, 3.6, .6, .2, 1.1, 1.6, iTRIM, BOLT),
    B(ANY, 0, -3.6, -1.6, 2.1, 5.4, 3, iDARK, FIXED), B(ANY, 0, -3.2, 6, 1.8, 3.6, 3.8, iSTEEL, MAG), B(PLAINQ | MIRROR, 2.4, -1.6, 24, .7, .7, 9, iSTEEL, FIXED),
    B(WHOLE, 0, -.6, -10, 2.2, 4.4, 12, iTIMBER, FIXED), RT(ELEM, 18, 0, Q(1.8), 650, 27, 27, 16, iGLOW, FIXED),
#define END4 (END3 + 33)
    // Launcher.
    T(ANY, 0, 1.6, 8, 5.4, 26, iBODY, FIXED), T(ANY, 0, 1.6, -3.5, 5.9, 1.5, iDARK, FIXED), T(ANY, 0, 1.6, 8, 5.9, 1.5, iDARK, FIXED), T(ANY, 0, 1.6, 18, 5.8, 1.2, iHAZARD, FIXED),
    RT(C0, 11, 0, Q(1.6), Q(22.6), 96, 118, 64, iSTEEL, FIXED), RT(C0, 12, 0, Q(1.6), Q(24.7), 90, 90, 5, iHOLE, FIXED),
    RB(C1, 11, 0, Q(1.6), Q(23), 204, 204, 80, iBODY, FIXED), RB(C1, 12, 0, Q(1.6), Q(25.6), 150, 150, 5, iHOLE, FIXED),      // square
    RT(C2, 11, 0, Q(1.6), Q(22.6), 84, 160, 80, iTRIM, FIXED), RT(C2, 12, 0, Q(1.6), Q(25.2), 134, 134, 0, iHOLE, FIXED),     // a funnel
    RT(ANY, 0, 0, Q(1.6), Q(-6.6), 83, 86, 48, iDARK, FIXED), T(ANY, 0, 1.6, -8.2, 2.5, .4, iGLOW, FIXED),
    RT(S0, 0, 0, Q(-5.8), 112, 40, 40, 144, iSTEEL, DRUM), T(S0, 0, -5.8, 11.6, 2, .5, iTRIM, DRUM), T(S0, 0, -5.8, 2.4, 2, .5, iTRIM, DRUM),
    B(S1, 0, -7, 7, 4, 7, 7.5, iSTEEL, DRUM), B(S1, 0, -10.6, 7, 4.6, 1.4, 8.2, iTRIM, DRUM),
    RT(BIG | MIRROR, 0, 40, Q(-5.4), 112, 34, 34, 140, iSTEEL, DRUM),
    B(ANY, -5.8, 2.6, 4, 1.4, 4.6, 7, iDARK, FIXED), B(ANY, -6.6, 2.8, 4, .3, 3, 5, iGLOW, FIXED), B(ANY, 0, 7.6, 3, 2.2, 1.6, 14, iDARK, FIXED), B(ANY, 0, 9, -1, 2.8, 2.6, 3, iTRIM, FIXED),
    B(ANY, 0, -6.4, -3, 2.4, 7, 3.4, iDARK, FIXED), T(SPLITS, 0, 10.6, 10, 2.5, 18, iSTEEL, FIXED),
    T(ELEM, -4, 6.4, 7, 1.6, 12, iGLOW, FIXED), T(NOELEM, 3.8, 6.6, 6, 1.4, 16, iTIMBER, FIXED),
#define END5 (END4 + 26)
    // What legendaries carry, about the middle of it and at half size: a flask
    // of something red; an ear trumpet; dynamite, with the fuse; a wad of cash.
    RT(ANY, 0, 0, 0, 0, 14, 14, 44, iBLOOD, FIXED), RT(ANY, 0, 0, 0, 27, 8, 8, 12, iSTEEL, FIXED),
    RT(ANY, 0, 0, 6, 0, 20, 6, 50, iTRIM, FIXED), RT(ANY, 0, 0, 6, -27, 16, 16, 0, iHOLE, FIXED),
    RT(ANY, 0, 0, -9, 0, 10, 10, 50, iBLOOD, FIXED), RT(ANY, 0, 0, 9, 0, 10, 10, 50, iBLOOD, FIXED), RB(ANY, 0, 0, 12, -30, 3, 3, 14, iHAZARD, FIXED),
    RB(ANY, 0, 0, 0, 0, 20, 15, 44, iCASH, FIXED), RB(ANY, 0, 0, 0, 0, 21, 16, 9, iHAZARD, FIXED),
#define ENDQ (END5 + 9)
};
static_assert(sizeof(Part) == 10 && sizeof PART / 10 == ENDQ, "the parts are miscounted");
static const uint8_t FROM[11] = { 0, END0, END1, END2, END3, END4, END5, END5 + 2, END5 + 4, END5 + 7, ENDQ };
static uint32_t have;                                       // which Whens hold for this gun
static uint16_t ink[12];

// Parts FROM[set] on, s times the size, about (x, y, z).
SMALLER static void parts(const Gun &g, int set, int x, int y, int z, int s) {
    for (const Part *p = PART + FROM[set], *e = PART + FROM[set + 1]; p < e; p++) {
        if (!(have >> (p->when & 31) & 1)) continue;
        const Vary &v = VARY[p->var];
        int py = y + p->y * s - v.ym * g.clip, pz = z + p->z * s + v.zq * g.barrel, h = p->h * s + v.hm * g.clip, l = p->l * s + v.lq * g.barrel;
        Tag t = (Tag)(p->kind >> 4 & 7);
        for (int i = 0; i < v.n; i++, pz += v.dz)
            for (int side = p->when & MIRROR ? -1 : 1; side < 2; side += 2)
                (p->kind & 128 ? boxAt : tubeAt)(x + p->x * side * s, py, pz, p->w * s, h, l, ink[p->kind & 15], t);
    }
}

// Every gun, built up from its rolled choices.
SMALLER static void build(const Gun &g, int &tipY, int &tipZ) {
    static const int16_t TIP[6][3] = { { Q(2.3), 192, 19 }, { Q(1.6), 304, 19 }, { Q(1.8), 448, 29 }, { Q(2.4), 448, 19 }, { Q(1.8), Q(52.5), 32 }, { Q(1.6), 416, 16 } };
    int q = g.barrel, f = g.fam;
    bool two = g.quirk == SPLIT || (q & 1);
    have = 1u << ANY | P->whole << WHOLE | (g.scope != 0) << SCOPED | 1u << (g.scope == 2 ? BIG : SMALL) | 1u << (g.el ? ELEM : NOELEM) | 1u << (two ? TWO : ONE)
         | (q > 0) << Q1 | (q > 1) << Q2 | (q > 2) << Q3 | (g.quirk == SPLIT) << SPLITS | (g.quirk == NONE) << PLAINQ | 1u << (C0 + g.clip) | (g.scope == 0) << S0 | (g.scope == 1) << S1
         | (g.stock == 1) << K1 | (g.stock == 2 && !g.quirk) << K2 | (g.stock == 3) << K3;
    parts(g, f, 0, 0, 0, 1);
    tipY = TIP[f][0]; tipZ = TIP[f][1] + q * TIP[f][2];
    if (f < SHOTGUN) {                                      // a barrel's end, and its hole
        int r = f == SMG ? 16 : 15;
        if (q > 1) tubeAt(0, tipY, tipZ, r * 17 / 10, r * 17 / 10, 48, STEEL);
        tubeAt(0, tipY, tipZ + (q > 1 ? 25 : 2), r * 11 / 16, r * 11 / 16, 4, HOLE);
        if (q > 1) tipZ += 32;
    }
    if (!g.quirk) return;
    // A legendary's own part: it says what the gun does before you read the card.
    static const int16_t AT[6][5] = {                       // the middle of it, then its horns' x and y
        { -50, 42, 66, 40, 52 }, { -58, 34, 70, 44, 50 }, { -54, 34, 110, 44, 46 }, { 0, 62, 40, 50, 62 }, { -52, 26, 100, 42, 40 }, { 0, 132, 90, 84, 122 } };
    static const uint8_t HALF[7] = { 0, 0, 13, 8, 18, 7, 0 };
    const int16_t *a = AT[f];
    const int s = f == LAUNCHER ? 3 : 2, x = a[0], y = a[1] + (x ? 0 : HALF[g.quirk] * s), z = a[2];      // on top: resting on the gun
    if (g.quirk == SPLIT) {                                 // a whole second barrel (the big two have their own)
        if (f == SHOTGUN || f == LAUNCHER) return;
        tubeAt(x, y, (z + tipZ) / 2, 23, 23, tipZ - z, STEEL); tubeAt(x, y, tipZ - 14, 30, 30, 26, trim);
    } else if (g.quirk == BULLY) {                          // horns
        boxAt(0, a[4], z + 20, a[3] * 2 + 28, 11 * s, 11 * s, BONE);
        for (int i = -1; i < 2; i += 2) boxAt(i * (a[3] + 14), a[4] + 17 * s, z + 20, 8 * s, 26 * s, 8 * s, BONE);
    } else parts(g, 4 + g.quirk, x, y, z, s);
}

// Each name is a model of its own: how wide, tall and long (sixteenths), and
// what it's made of in place of steel and wood.
enum Finish : uint8_t { STOCK, BLACK, IVORY, BRASS, PLASTIC };
static const uint16_t METAL[3] = { 0xEFF0, 0x888E, 0x8CCD }, GRIP[3] = { 0xFFF0, 0x88CE, 0xEFF0 };
#define MK(w, h, l, f) (uint16_t)((w - 8) << 12 | (h - 8) << 8 | (l - 8) << 4 | f)
static const uint16_t MODEL[6][5] = {
    // Peashooter, sidearm, stinger, snub, handshake.
    { MK(12, 13, 21, STOCK), MK(16, 16, 16, BLACK), MK(12, 19, 17, PLASTIC), MK(22, 18, 11, IVORY), MK(21, 21, 18, BRASS) },
    // Buzzer, chatterbox, hose, hornet, gossiper.
    { MK(14, 14, 13, BLACK), MK(20, 21, 12, IVORY), MK(13, 14, 22, STOCK), MK(16, 15, 17, BRASS), MK(23, 15, 16, PLASTIC) },
    // Longarm, rattler, marshal, drummer, negotiator.
    { MK(13, 14, 20, STOCK), MK(16, 16, 15, PLASTIC), MK(15, 19, 17, IVORY), MK(22, 19, 12, BRASS), MK(19, 20, 17, BLACK) },
    // Doorbell, boomstick, greeter, widower, knocker.
    { MK(15, 15, 12, BRASS), MK(17, 17, 16, STOCK), MK(20, 18, 12, PLASTIC), MK(14, 14, 20, BLACK), MK(23, 20, 15, IVORY) },
    // Needle, telegram, long word, stargazer, memo.
    { MK(11, 12, 18, IVORY), MK(16, 16, 16, STOCK), MK(14, 14, 20, BLACK), MK(20, 20, 15, PLASTIC), MK(18, 17, 11, BRASS) },
    // Thumper, mailbox, kettle, overtime, severance.
    { MK(17, 17, 12, BLACK), MK(19, 17, 16, STOCK), MK(20, 20, 10, BRASS), MK(13, 13, 20, PLASTIC), MK(17, 19, 16, IVORY) } };

SMALLER void gunPrepare(const Gun &g, const Pose &p) {
    int cy = cos14(p.yaw), sy = sin14(p.yaw), cp = cos14(p.pitch), sp = sin14(p.pitch), cr = cos14(p.roll), sr = sin14(p.roll);
    // Roll about z, then pitch about x, then yaw about y (as in the mockup).
    int32_t a0 = cr, a1 = -sr, z0 = -(sr * sp >> 14), z1 = -(cr * sp >> 14), z2 = cp;
    M[0] = (a0 * cy + z0 * sy) >> 14; M[1] = (a1 * cy + z1 * sy) >> 14; M[2] = z2 * sy >> 14;
    M[3] = sr * cp >> 14; M[4] = cr * cp >> 14; M[5] = sp;
    M[6] = (z0 * cy - a0 * sy) >> 14; M[7] = (z1 * cy - a1 * sy) >> 14; M[8] = z2 * cy >> 14;
    OX = p.x; OY = p.y; OZ = p.z;
    gunFaces = 0; used = 0;
    ex = turnV(16384, 0, 0); ey = turnV(0, 16384, 0); ez = turnV(0, 0, 16384);
    int mk = MODEL[g.fam][g.noun];
    for (int i = 0; i < 9; i++) M[i] = M[i] * ((mk >> (12 - i % 3 * 4) & 15) + 8) >> 4;
    P = &p;
    body = BODY[g.colour]; trim = TRIM[g.rarity]; glow = g.el ? (uint16_t)(ELEMENT_C[g.el] * 0x1111) : trim;
    int ty = 0, tz = 0;
    static const uint16_t INKS[12] = { 0, 0, 0, STEEL, DARK, TIMBER, HAZARD, HOLE, SHELL, BLOOD, CASH, BONE };
    memcpy(ink, INKS, sizeof ink);
    ink[iBODY] = body; ink[iTRIM] = trim; ink[iGLOW] = glow;
    mk &= 15;
    if (mk) { ink[iSTEEL] = mk == PLASTIC ? body : METAL[mk - 1]; ink[iTIMBER] = mk == PLASTIC ? trim : GRIP[mk - 1]; }
    build(g, ty, tz);
#if CHGAME_DEBUG
    if (gunFaces > mostFaces) mostFaces = gunFaces;
    if (used > mostCorners) mostCorners = used;
#endif
    V t = turnV(0, ty, tz);
    P2 e = projectV({ t.x + OX, t.y + OY, t.z + OZ });
    tipX = (int16_t)(e.x >> 4); tipY_ = (int16_t)(e.y >> 4);
}
int gunLong(const Gun &g) { return (MODEL[g.fam][g.noun] >> 4 & 15) + 8; }
void gunTip(int &x, int &y) { x = tipX; y = tipY_; }

RAMFUNC(gunSpan) static void gunSpan(int32_t *z, uint8_t *c, int n, int32_t w, int32_t gx, uint8_t col, int odd) {
    uint8_t a = odd ? col >> 4 : col & 15, b = odd ? col & 15 : col >> 4;
    for (; n > 0; n--, w += gx) {
        if (w > *z) { *z = w; *c = a; }
        z++; c++;
        uint8_t t = a; a = b; b = t;
    }
}
// One finished line into the screen: its colours, and the ink outline round
// the whole gun. over: the line above's colours (255: nothing there).
RAMFUNC(gunRow) static void gunRow(uint8_t *row, const uint8_t *cur, uint8_t *over, int x0, int x1) {
    for (int x = x0; x < x1; x++) {
        uint8_t c = cur[x], up = over[x], *p = row + (x >> 1);
        int k = x & 1 ? 4 : 0;
        if (c != 255) {
            *p = (uint8_t)((*p & (0xF0 >> k)) | c << k);
            if (up == 255 && row >= gfx_fb + 64) p[-64] &= (uint8_t)(0xF0 >> k);
        } else if (up != 255 || (x && cur[x - 1] != 255) || (x < 127 && cur[x + 1] != 255)) *p &= (uint8_t)(0xF0 >> k);
        over[x] = c;
    }
}

void gunDraw() {
    int32_t *z = (int32_t *)gfx_chunkScratch();             // idle: no frame is going out
    uint8_t *cur = (uint8_t *)(z + 128), *over = cur + 128, *act = over + 128;
    int nAct = 0, next = 0, px0 = 128, px1 = 0;
    memset(over, 255, 128);
    for (int y = 0; y < VH; y++) {
        while (next < gunFaces && face[order[next]].y0 == y) act[nAct++] = order[next++];
        if (!nAct && px1 <= px0) { if (next >= gunFaces) break; continue; }
        memset(z, 0, 512); memset(cur, 255, 128);
        int lo = 128, hi = 0;
        for (int i = 0; i < nAct;) {
            Face &f = face[act[i]];
            if (y >= f.y1) { act[i] = act[--nAct]; continue; }
            if (y >= f.nl) edge(f, true, y);
            if (y >= f.nr) edge(f, false, y);
            int32_t xa = f.xl < f.xr ? f.xl : f.xr, xb = f.xl < f.xr ? f.xr : f.xl;
            int x0 = (xa + 2047) >> 12, x1 = (xb + 2047) >> 12;
            if (x0 < 0) x0 = 0;
            if (x1 > 128) x1 = 128;
            if (x0 < x1) {
                gunSpan(z + x0, cur + x0, x1 - x0, f.w + x0 * f.gx, f.gx, f.col, (x0 + y) & 1);
                if (x0 < lo) lo = x0;
                if (x1 > hi) hi = x1;
            }
            f.xl += f.sl * 32; f.xr += f.sr * 32; f.w += f.gy;
            i++;
        }
        int a = lo < px0 ? lo : px0, b = hi > px1 ? hi : px1;
        if (a) a--;
        if (b < 128) b++;
        gunRow(gfx_fb + y * 64, cur, over, a, b);
        px0 = lo; px1 = hi;
    }
}

const uint8_t HOT[5][4] = { { 8, 12, 7, 13 }, { 8, 12, 7, 13 }, { 8, 12, 2, 10 }, { 8, 2, 10, 1 }, { 8, 12, 9, 1 } };

RAMFUNC(run) static void run(int y, int l, int r, uint8_t cc) {      // a row of the view, l..r
    if (l < 0) l = 0;
    if (r > 127) r = 127;
    if (l > r) return;
    uint8_t *p = gfx_fb + y * 64 + (l >> 1);
    if (l & 1) { *p = (uint8_t)((*p & 0x0F) | (cc & 0xF0)); p++; l++; }
    for (; l < r; l += 2) *p++ = cc;
    if (l == r) *p = (uint8_t)((*p & 0xF0) | (cc & 0x0F));
}
// A filled shape with no dents, its corners in order.
static void fillShape(const int16_t (*v)[2], int n, uint8_t c) {
    int top = 0;
    for (int i = 1; i < n; i++) if (v[i][1] < v[top][1]) top = i;
    int il = top, ir = top, y = v[top][1], yl = y, yr = y;
    int32_t xl = 0, xr = 0, sl = 0, sr = 0;
    c = (uint8_t)(c * 0x11);
    for (int left = n; y < VH;) {
        while (y >= yl) { if (!left--) return; int j = il ? il - 1 : n - 1, h = v[j][1] - v[il][1]; if (h < 0) return; if (h) { sl = ((v[j][0] - v[il][0]) << 12) / h; xl = v[il][0] << 12; } yl = v[j][1]; il = j; }
        while (y >= yr) { if (!left--) return; int j = ir + 1 < n ? ir + 1 : 0, h = v[j][1] - v[ir][1]; if (h < 0) return; if (h) { sr = ((v[j][0] - v[ir][0]) << 12) / h; xr = v[ir][0] << 12; } yr = v[j][1]; ir = j; }
        if (y >= 0) { int a = xl >> 12, b = xr >> 12; if (a < b) run(y, a, b, c); else run(y, b, a, c); }
        y++; xl += sl; xr += sr;
    }
}
// A spiky blast: up to four stars, one inside the next.
SMALLER void star(int x, int y, int r, int el, uint16_t seed, int layers, int wide) {
    if (r < 2) return;
    int n = r < 14 ? 6 : 7 + (seed & 3);
    static const uint16_t SC[4] = { 256, 222, 174, 108 };
    uint16_t st = (uint16_t)(65536 / n);
    for (int l = 0; l < layers; l++) {
        int R = r * SC[l] >> 8, q = R * 115 >> 8;
        uint8_t c = HOT[el][3 - l];
        int16_t v[10][2];
        uint16_t a = seed;
        for (int i = 0; i < n; i++, a += st) { v[i][0] = (int16_t)(x + (cos14(a) * q >> 14) * wide / 256); v[i][1] = (int16_t)(y + (sin14(a) * q >> 14)); }
        fillShape(v, n, c);
        a = (uint16_t)(seed + st / 2);
        for (int i = 0; i < n; i++, a += st) {
            int j = i + 1 < n ? i + 1 : 0, tip = R * (190 + (int)((seed * (i + 3) * 7u >> 4) & 63)) >> 8;
            int16_t t[3][2] = { { v[i][0], v[i][1] }, { (int16_t)(x + (cos14(a) * tip >> 14) * wide / 256), (int16_t)(y + (sin14(a) * tip >> 14)) }, { v[j][0], v[j][1] } };
            fillShape(t, 3, c);
        }
    }
}
