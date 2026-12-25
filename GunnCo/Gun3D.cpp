// The guns: boxes and tubes, turned and lit live in integers, then drawn a
// line at a time with a depth buffer one line tall (a whole one wouldn't fit).
#pragma GCC optimize("O2")
#include "Common.h"
#include <string.h>

struct Face {
    int32_t xl, xr;                 // the left and right edges, in 1/4096 pixel
    int32_t w, gx, gy;              // 1/depth at x = 0 on the current line, and how it changes
    int16_t sl, sr;                 // the edges' slopes, 1/128 pixel a line
    uint16_t v;                     // its corners in the pool
    uint8_t n, il, ir, nl, nr;      // corners; the edges' next corner; the lines they last to
    uint8_t y0, y1, col;            // lines; two colours, dithered
};
static const int MAXF = 88, POOL = 374;
static Face face[MAXF];
static struct { int16_t x, y; } pool[POOL];     // 1/16 pixels
static uint8_t order[MAXF];
uint16_t gunFaces;
static uint16_t used;
static int16_t tipX, tipY_;
#if CHGAME_DEBUG
uint16_t mostFaces, mostCorners, lost;
#endif

static int32_t M[9];                // the turn, 1/16384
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
            if (left) { f.xl = x; f.sl = (int16_t)(s >> 5); f.il = (uint8_t)j; f.nl = (uint8_t)last; }
            else { f.xr = x; f.sr = (int16_t)(s >> 5); f.ir = (uint8_t)j; f.nr = (uint8_t)last; }
            return;
        }
        i = j;
    }
    if (left) f.nl = 255; else f.nr = 255;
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
    f.gx = (int32_t)((((int64_t)(b.w - a.w) * cy - (int64_t)(c.w - a.w) * by) << 8) / de);     // 1/16 a pixel...
    f.gy = (int32_t)((((int64_t)(c.w - a.w) * bx - (int64_t)(b.w - a.w) * cx) << 8) / de);
    const int32_t STEEP = 1 << 24;                          // a sliver, edge on: keep its sums in range
    f.gx = f.gx > STEEP ? STEEP : f.gx < -STEEP ? -STEEP : f.gx; f.gy = f.gy > STEEP ? STEEP : f.gy < -STEEP ? -STEEP : f.gy;
    f.w = (a.w << 4) + (int32_t)((int64_t)f.gx * (8 - a.x) + (int64_t)f.gy * (y0 * 16 + 8 - a.y) >> 4);   // ...so w is <<4
    f.v = used; f.n = (uint8_t)n; f.il = f.ir = (uint8_t)top; f.y0 = (uint8_t)y0; f.y1 = (uint8_t)y1; f.nl = f.nr = 0;
    for (int i = 0; i < n; i++) { pool[used].x = (int16_t)p[ix[i]].x; pool[used++].y = (int16_t)p[ix[i]].y; }
    if (de < 0) for (int i = 0, j = n - 1; i < j; i++, j--) { auto t = pool[f.v + i]; pool[f.v + i] = pool[f.v + j]; pool[f.v + j] = t; }
    if (de < 0) f.il = f.ir = (uint8_t)(n - 1 - top);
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

static V ex, ey, ez;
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
static V along(const V &e, int k) { return { e.x * k >> 14, e.y * k >> 14, e.z * k >> 14 }; }
static void boxAt(int x, int y, int z, int w, int h, int l, uint16_t ramp, Tag t = FIXED) {
    static const uint8_t SIDE[6][4] = { { 0, 2, 6, 4 }, { 1, 3, 7, 5 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 1, 3, 2 }, { 4, 5, 7, 6 } };
    V c = place(x, y, z, t), A = along(ex, w / 2), B = along(ey, h / 2), C = along(ez, l / 2);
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
    V c = place(x, y, z, t), C = along(ez, l / 2);
    P2 s[16];
    uint16_t st = (uint16_t)(65536 / n), rot = P->tag[t].rot, a = (uint16_t)(st / 2 + rot);
    for (int k = 0; k < n; k++, a += st) {
        int cs = cos14(a), sn = sin14(a);
        V d = { (ex.x * cs + ey.x * sn) >> 14, (ex.y * cs + ey.y * sn) >> 14, (ex.z * cs + ey.z * sn) >> 14 };
        s[k] = projectV({ c.x - C.x + (d.x * r >> 14), c.y - C.y + (d.y * r >> 14), c.z - C.z + (d.z * r >> 14) });
        s[k + n] = projectV({ c.x + C.x + (d.x * r2 >> 14), c.y + C.y + (d.y * r2 >> 14), c.z + C.z + (d.z * r2 >> 14) });
    }
    a = (uint16_t)(st + rot);
    int in = (r + r2) / 2 * (n == 4 ? 181 : n == 6 ? 222 : 236) >> 8;       // the flats' distance from the middle
    for (int k = 0; k < n; k++, a += st) {
        int cs = cos14(a), sn = sin14(a);
        V d = { (ex.x * cs + ey.x * sn) >> 14, (ex.y * cs + ey.y * sn) >> 14, (ex.z * cs + ey.z * sn) >> 14 };
        uint8_t ix[4] = { (uint8_t)k, (uint8_t)((k + 1) % n), (uint8_t)(n + (k + 1) % n), (uint8_t)(n + k) };
        addFace(s, ix, 4, d, { c.x + (d.x * in >> 14), c.y + (d.y * in >> 14), c.z + (d.z * in >> 14) }, ramp, P->lit);
    }
    uint8_t ix[8];
    for (int k = 0; k < n; k++) ix[k] = (uint8_t)k;
    addFace(s, ix, n, { -ez.x, -ez.y, -ez.z }, { c.x - C.x, c.y - C.y, c.z - C.z }, ramp, P->lit);
    for (int k = 0; k < n; k++) ix[k] = (uint8_t)(k + n);
    addFace(s, ix, n, ez, { c.x + C.x, c.y + C.y, c.z + C.z }, ramp, P->lit);
}
#define BOX(x, y, z, w, h, l, ...) boxAt(Q(x), Q(y), Q(z), Q(w), Q(h), Q(l), __VA_ARGS__)
#define TUBE(x, y, z, r, l, ...) tubeAt(Q(x), Q(y), Q(z), Q(r), Q(r), Q(l), __VA_ARGS__)

// A barrel's end; returns where the shot comes out. All in 1/16 units.
static int muzzle(int y, int z, int r, int kind) {
    if (kind > 1) tubeAt(0, y, z, r * 17 / 10, r * 17 / 10, 48, STEEL);
    tubeAt(0, y, z + (kind > 1 ? 25 : 2), r * 11 / 16, r * 11 / 16, 4, HOLE);
    return z + (kind > 1 ? 32 : 0);
}

// A legendary's own part: it says what the gun does before you read the card.
static void special(int quirk, int fam, int tipZ) {
    static const int16_t AT[6][5] = {                       // the middle of it, then its horns' x and y
        { -50, 42, 66, 40, 52 }, { -58, 34, 70, 44, 50 }, { -54, 34, 110, 44, 46 }, { 0, 62, 40, 50, 62 }, { -52, 26, 100, 42, 40 }, { 0, 132, 90, 84, 122 } };
    const int16_t *a = AT[fam];
    const int s = fam == LAUNCHER ? 3 : 2, x = a[0], z = a[2];
    static const uint8_t HALF[7] = { 0, 0, 13, 8, 18, 7, 0 };
    const int y = a[1] + (x ? 0 : HALF[quirk] * s);         // on top: resting on the gun, not floating
    switch (quirk) {
    case SPLIT:                                             // a whole second barrel (the big two have their own)
        if (fam == SHOTGUN || fam == LAUNCHER) return;
        tubeAt(x, y, (z + tipZ) / 2, 23, 23, tipZ - z, STEEL); tubeAt(x, y, tipZ - 14, 30, 30, 26, trim);
        break;
    case THIRSTY:                                           // a flask of something red
        tubeAt(x, y, z, 14 * s, 14 * s, 44 * s, BLOOD); tubeAt(x, y, z + 27 * s, 8 * s, 8 * s, 12 * s, STEEL);
        break;
    case GOSSIP:                                            // an ear trumpet
        tubeAt(x, y + 12, z, 20 * s, 6 * s, 50 * s, trim); tubeAt(x, y + 12, z - 25 * s - 3, 16 * s, 16 * s, 0, HOLE);
        break;
    case TANTRUM:                                           // dynamite, with the fuse
        for (int i = -1; i < 2; i += 2) tubeAt(x, y + i * 9 * s, z, 10 * s, 10 * s, 50 * s, BLOOD);
        boxAt(x, y + 12 * s, z - 30 * s, 3 * s, 3 * s, 14 * s, HAZARD);
        break;
    case REFUND:                                            // a wad of cash and a coin
        boxAt(x, y, z, 20 * s, 15 * s, 44 * s, CASH); boxAt(x, y, z, 21 * s, 16 * s, 9 * s, HAZARD);
        break;
    case BULLY:                                             // horns
        boxAt(0, a[4], z + 20, a[3] * 2 + 28, 11 * s, 11 * s, BONE);
        for (int i = -1; i < 2; i += 2) boxAt(i * (a[3] + 14), a[4] + 17 * s, z + 20, 8 * s, 26 * s, 8 * s, BONE);
    }
}

// Every gun, built up from its rolled choices (the mockup's shapes).
static void build(const Gun &g, int &tipY, int &tipZ) {
    const int q = g.barrel, m = g.clip;
    const bool all = P->whole;                              // the stock is behind you unless it's on show
    switch (g.fam) {
    case PISTOL:
        BOX(0, .2, 4, 2.6, 2, 9, body); BOX(0, 2.3, 4.6, 2.9, 2.4, 11, STEEL, SLIDE); BOX(0, 2.5, .2, 3, 1.6, 1.2, DARK, SLIDE); BOX(0, 2.4, 6, 3, .7, 5, trim, SLIDE);
        tubeAt(0, Q(2.3), Q(10.8) + q * 10, 15, 15, Q(2.4) + q * 19, DARK);
        BOX(0, -3.6, -.4, 2.2, 6.4, 3.4, DARK); BOX(0, -3.6, -.4, 2.5, 3.6, 2, body); BOX(0, -7.2, -.4, 2.5, 1.2, 3.8, trim, MAG);
        BOX(0, -1.6, 3.6, .6, .6, 3.4, STEEL); BOX(0, 3.9, 9.4, .5, .8, .7, trim, SLIDE);
        if (g.scope) BOX(0, 4.4, 2.5, 1.8, 1.8, 2.6, glow, SLIDE);
        if (g.el) TUBE(0, -.9, 8, 1, 4, glow);
        tipY = Q(2.3); tipZ = muzzle(tipY, 192 + q * 19, 15, q);
        break;
    case SMG:
        BOX(0, 1.2, 3, 3.6, 4.2, 13, body); BOX(0, 3.6, 3, 2, .9, 12, STEEL); tubeAt(0, Q(1.6), 192 + q * 10, 32, 32, 112 + q * 16, DARK);
        for (int i = 0; i < 3 + q; i++) tubeAt(0, Q(1.6), Q(10.2) + i * 35, 37, 37, 11, i & 1 ? trim : STEEL);
        tubeAt(0, Q(1.6), 272 + q * 19, 16, 16, 64, STEEL);
        BOX(0, -3.6, -1.5, 2.1, 5.6, 3, DARK); boxAt(0, Q(-4.6) - m * 11, 80, 30, Q(7.4) + m * 26, 48, STEEL, MAG); boxAt(0, -128 - m * 22, 80, 35, 16, 54, trim, MAG);
        BOX(-1.95, 1.5, 3, .3, 1, 8, trim); BOX(1.6, 4, 0, 1.8, 1, 1.4, STEEL, SLIDE);
        if (all) BOX(0, 1, -7, 1.2, 2.6, 7, STEEL);
        if (g.scope) TUBE(0, 5.4, 3, 1.3, 4, DARK);
        if (g.el) TUBE(0, -1.4, 11.5, 1.2, 5, glow);
        tipY = Q(1.6); tipZ = muzzle(tipY, 304 + q * 19, 16, q);
        break;
    case RIFLE:
        BOX(0, 1.2, 3, 3.2, 4.4, 14, body); BOX(0, 1.4, 14, 3.4, 3.4, 10, TIMBER);
        for (int i = 0; i < 4; i++) boxAt(0, Q(1.4), Q(10.6) + i * 37, 59, 26, 16, DARK);
        tubeAt(0, Q(1.8), 368 + q * 13, 15, 15, 160 + q * 32, STEEL);
        BOX(0, -3.8, -1.6, 2.1, 5.6, 3, DARK); BOX(0, -3, 6, 1.9, 4.6, 3.2, STEEL, MAG); boxAt(0, Q(-6.4) - m * 10, 112, 30, 64 + m * 16, 51, STEEL, MAG);
        boxAt(0, Q(-8.6) - m * 16, Q(7.4), 35, 16, 56, trim, MAG); BOX(-1.75, 1.8, 3, .3, 1, 10, trim);
        if (all) { BOX(0, .2, -9, 2.2, 3.6, 10, body); BOX(0, -.6, -13.6, 2.6, 6, 1.4, DARK); }
        if (g.scope == 2) { TUBE(0, 5, 4, 1.7, 9, DARK); TUBE(0, 5, 8.6, 2, .6, glow); } else { TUBE(0, 5, 4, 1.3, 5, DARK); TUBE(0, 5, 6.6, 1.4, .6, glow); }
        BOX(0, 3.7, 4, 1, 1.4, 2, STEEL);
        if (g.el) BOX(0, 3.4, 14, 1.2, .9, 9, glow);
        tipY = Q(1.8); tipZ = muzzle(tipY, 448 + q * 29, 15, q);
        break;
    case SHOTGUN: {
        bool two = g.quirk == SPLIT || (q & 1);
        BOX(0, 1, 2, 3.8, 4.6, 11, body);
        for (int k = two ? -1 : 0; k <= (two ? 1 : 0); k += 2) {
            int x = k * 27;
            tubeAt(x, Q(2.4), 272 + q * 10, 28, 28, 320 + q * 19, STEEL); tubeAt(x, Q(2.4), Q(26.6) + q * 19, 34, 34, 26, trim); tubeAt(x, Q(2.4), 440 + q * 19, 22, 22, 5, HOLE);
        }
        TUBE(0, -.8, 15, 1.3, 15, DARK); boxAt(0, -16, 240, two ? 90 : 67, 54, 128, TIMBER, PUMP);
        for (int i = 0; i < 2; i++) boxAt(0, -16, Q(13.2) + i * 58, two ? 94 : 72, 42, 12, DARK, PUMP);
        BOX(0, -3.6, -2, 2.2, 5.4, 3.2, TIMBER);
        if (all) BOX(0, -.4, -10, 2.4, 4, 11, TIMBER);
        for (int i = 0; i < 4; i++) tubeAt(Q(-2.3), Q(1.6), -16 + i * 30, 13, 13, 22, SHELL);
        BOX(0, 3.6, 2, 1.2, .8, 9, trim);
        if (g.el) BOX(0, 4.6, 18, 1, 1, 12, glow);
        tipY = Q(2.4); tipZ = 448 + q * 19;
        break;
    }
    case SNIPER:
        BOX(0, .6, 3, 3, 4, 15, body); BOX(0, 0, 15, 2.6, 2.8, 14, TIMBER); BOX(0, -1.6, 15, 2.8, .7, 14, trim);
        tubeAt(0, Q(1.8), 528 + q * 16, 16, 16, 512 + q * 32, STEEL);
        for (int i = 1; i < 4; i++) tubeAt(0, Q(1.8), 352 + i * 80, 22, 22, 13, i & 1 ? trim : DARK);
        boxAt(0, Q(1.8), Q(50.5) + q * 32, 74, 38, 58, DARK); boxAt(0, Q(1.8), Q(49.6) + q * 32, 80, 16, 14, STEEL);
        TUBE(0, 6, 4, 1.9, 13, DARK); TUBE(0, 6, 11.6, 2.9, 4, DARK); TUBE(0, 6, -3, 2.5, 3, DARK); TUBE(0, 6, -4.55, 1.9, .2, glow); TUBE(0, 6, 13.7, 2.3, .2, glow);
        BOX(0, 8.3, 4, 1.6, 1.4, 1.8, trim); BOX(0, 4, 4, 1, 1.6, 6, STEEL);
        TUBE(2.4, 1.8, 1, .7, 3, STEEL, BOLT); TUBE(3.6, .6, .2, 1.1, 1.6, trim, BOLT);
        BOX(0, -3.6, -1.6, 2.1, 5.4, 3, DARK); BOX(0, -3.2, 6, 1.8, 3.6, 3.8, STEEL, MAG);
        if (!g.quirk) BOX(-2.4, -1.6, 24, .7, .7, 9, STEEL), BOX(2.4, -1.6, 24, .7, .7, 9, STEEL);
        if (all) BOX(0, -.6, -10, 2.2, 4.4, 12, TIMBER);
        if (g.el) for (int i = 0; i < 2; i++) tubeAt(0, Q(1.8), 650 + i * 56, 27, 27, 16, glow);
        tipY = Q(1.8); tipZ = Q(52.5) + q * 32;
        break;
    default:
        TUBE(0, 1.6, 8, 5.4, 26, body); TUBE(0, 1.6, -3.5, 5.9, 1.5, DARK); TUBE(0, 1.6, 8, 5.9, 1.5, DARK);
        TUBE(0, 1.6, 18, 5.8, 1.2, HAZARD);
        tubeAt(0, Q(1.6), Q(22.6) + q * 8, 96, 118, 64 + q * 16, STEEL); tubeAt(0, Q(1.6), Q(24.7) + q * 16, 90, 90, 5, HOLE);
        tubeAt(0, Q(1.6), Q(-6.6), 83, 86, 48, DARK); TUBE(0, 1.6, -8.2, 2.5, .4, glow);
        tubeAt(0, Q(-5.8), 112, 40, 40, 144, STEEL, DRUM); TUBE(0, -5.8, 11.6, 2, .5, trim, DRUM); TUBE(0, -5.8, 2.4, 2, .5, trim, DRUM);
        BOX(-5.8, 2.6, 4, 1.4, 4.6, 7, DARK); BOX(-6.6, 2.8, 4, .3, 3, 5, glow); BOX(0, 7.6, 3, 2.2, 1.6, 14, DARK); BOX(0, 9, -1, 2.8, 2.6, 3, trim);
        BOX(0, -6.4, -3, 2.4, 7, 3.4, DARK);
        if (g.quirk == SPLIT) TUBE(0, 10.6, 10, 2.5, 18, STEEL);
        if (g.el) TUBE(-4, 6.4, 7, 1.6, 12, glow); else TUBE(3.8, 6.6, 6, 1.4, 16, TIMBER);
        tipY = Q(1.6); tipZ = 416 + q * 16;
    }
}

void gunPrepare(const Gun &g, const Pose &p) {
    int cy = cos14(p.yaw), sy = sin14(p.yaw), cp = cos14(p.pitch), sp = sin14(p.pitch), cr = cos14(p.roll), sr = sin14(p.roll);
    // Roll about z, then pitch about x, then yaw about y (as in the mockup).
    int32_t a0 = cr, a1 = -sr, z0 = -(sr * sp >> 14), z1 = -(cr * sp >> 14), z2 = cp;
    M[0] = (a0 * cy + z0 * sy) >> 14; M[1] = (a1 * cy + z1 * sy) >> 14; M[2] = z2 * sy >> 14;
    M[3] = sr * cp >> 14; M[4] = cr * cp >> 14; M[5] = sp;
    M[6] = (z0 * cy - a0 * sy) >> 14; M[7] = (z1 * cy - a1 * sy) >> 14; M[8] = z2 * cy >> 14;
    OX = p.x; OY = p.y; OZ = p.z;
    gunFaces = 0; used = 0;
    ex = turnV(16384, 0, 0); ey = turnV(0, 16384, 0); ez = turnV(0, 0, 16384);
    P = &p;
    body = BODY[g.colour]; trim = TRIM[g.rarity]; glow = g.el ? (uint16_t)(ELEMENT_C[g.el] * 0x1111) : trim;
    int ty = 0, tz = 0;
    build(g, ty, tz);
    if (g.quirk) special(g.quirk, g.fam, tz);
#if CHGAME_DEBUG
    if (gunFaces > mostFaces) mostFaces = gunFaces;
    if (used > mostCorners) mostCorners = used;
#endif
    V t = turnV(0, ty, tz);
    P2 e = projectV({ t.x + OX, t.y + OY, t.z + OZ });
    tipX = (int16_t)(e.x >> 4); tipY_ = (int16_t)(e.y >> 4);
}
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
void star(int x, int y, int r, int el, uint16_t seed, int layers, int wide) {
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
