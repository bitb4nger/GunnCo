// The guns: boxes and tubes, turned and lit live in integers, then drawn a
// line at a time with a depth buffer one line tall (a whole one wouldn't fit).
#pragma GCC optimize("O2")
#include "Common.h"

struct Face {
    int32_t xl, xr;                 // the left and right edges, in 1/4096 pixel
    int32_t w, gx, gy;              // 1/depth at x = 0 on the current line, and how it changes
    int16_t sl, sr;                 // the edges' slopes, 1/128 pixel a line
    uint16_t v;                     // its corners in the pool
    uint8_t n, il, ir, nl, nr;      // corners; the edges' next corner; the lines they last to
    uint8_t y0, y1, col;            // lines; two colours, dithered
};
static const int MAXF = 96, POOL = 428;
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

void gunPrepare(const Gun &g, const Pose &p) {
    int cy = cos14(p.yaw), sy = sin14(p.yaw), cp = cos14(p.pitch), sp = sin14(p.pitch), cr = cos14(p.roll), sr = sin14(p.roll);
    // Roll about z, then pitch about x, then yaw about y (as in the mockup).
    int32_t m3 = sr * cp >> 14, m4 = cr * cp >> 14, m5 = sp, z0 = -(sr * sp >> 14), z1 = -(cr * sp >> 14), z2 = cp;
    M[0] = cr + 0; M[1] = -sr;
    int32_t a0 = M[0], a1 = M[1];
    M[0] = (a0 * cy + z0 * sy) >> 14; M[1] = (a1 * cy + z1 * sy) >> 14; M[2] = z2 * sy >> 14;
    M[3] = m3; M[4] = m4; M[5] = m5;
    M[6] = (z0 * cy - a0 * sy) >> 14; M[7] = (z1 * cy - a1 * sy) >> 14; M[8] = z2 * cy >> 14;
    OX = p.x; OY = p.y; OZ = p.z;
    gunFaces = 0; used = 0;
    static const uint8_t BOX[6][4] = { { 0, 2, 6, 4 }, { 1, 3, 7, 5 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 1, 3, 2 }, { 4, 5, 7, 6 } };
    V ex = turnV(16384, 0, 0), ey = turnV(0, 16384, 0), ez = turnV(0, 0, 16384);
    for (int i = 0; i < g.parts; i++) {
        const Part &q = g.part[i];
        const Move &mv = p.tag[q.tag];
        V c = turnV(q.x + mv.x, q.y + mv.y, q.z + mv.z);
        c.x += OX; c.y += OY; c.z += OZ;
        P2 s[16];
        if (!q.n) {
            V A = { ex.x * q.a >> 14, ex.y * q.a >> 14, ex.z * q.a >> 14 }, B = { ey.x * q.b >> 14, ey.y * q.b >> 14, ey.z * q.b >> 14 },
              C = { ez.x * q.c >> 14, ez.y * q.c >> 14, ez.z * q.c >> 14 };
            for (int k = 0; k < 8; k++) {
                int u = k & 1 ? 1 : -1, v = k & 2 ? 1 : -1, w = k & 4 ? 1 : -1;
                s[k] = projectV({ c.x + u * A.x + v * B.x + w * C.x, c.y + u * A.y + v * B.y + w * C.y, c.z + u * A.z + v * B.z + w * C.z });
            }
            for (int k = 0; k < 6; k++) {
                const V &e = k < 2 ? ex : k < 4 ? ey : ez, &h = k < 2 ? A : k < 4 ? B : C;
                int sg = k & 1 ? 1 : -1;
                addFace(s, BOX[k], 4, { e.x * sg, e.y * sg, e.z * sg }, { c.x + h.x * sg, c.y + h.y * sg, c.z + h.z * sg }, q.ramp, p.lit);
            }
        } else {
            int n = q.n;
            V C = { ez.x * q.c >> 14, ez.y * q.c >> 14, ez.z * q.c >> 14 };
            uint16_t st = (uint16_t)(65536 / n), a = (uint16_t)(st / 2 + mv.rot);
            for (int k = 0; k < n; k++, a += st) {
                int cs = cos14(a), sn = sin14(a);
                V d = { (ex.x * cs + ey.x * sn) >> 14, (ex.y * cs + ey.y * sn) >> 14, (ex.z * cs + ey.z * sn) >> 14 };
                s[k] = projectV({ c.x - C.x + (d.x * q.a >> 14), c.y - C.y + (d.y * q.a >> 14), c.z - C.z + (d.z * q.a >> 14) });
                s[k + n] = projectV({ c.x + C.x + (d.x * q.b >> 14), c.y + C.y + (d.y * q.b >> 14), c.z + C.z + (d.z * q.b >> 14) });
            }
            a = (uint16_t)(st + mv.rot);
            int r = (q.a + q.b) / 2;
            for (int k = 0; k < n; k++, a += st) {
                int cs = cos14(a), sn = sin14(a);
                V d = { (ex.x * cs + ey.x * sn) >> 14, (ex.y * cs + ey.y * sn) >> 14, (ex.z * cs + ey.z * sn) >> 14 };
                uint8_t ix[4] = { (uint8_t)k, (uint8_t)((k + 1) % n), (uint8_t)(n + (k + 1) % n), (uint8_t)(n + k) };
                int in = r * 236 >> 8;                      // the flat's distance from the middle
                addFace(s, ix, 4, d, { c.x + (d.x * in >> 14), c.y + (d.y * in >> 14), c.z + (d.z * in >> 14) }, q.ramp, p.lit);
            }
            uint8_t ix[8];
            for (int k = 0; k < n; k++) ix[k] = (uint8_t)k;
            addFace(s, ix, n, { -ez.x, -ez.y, -ez.z }, { c.x - C.x, c.y - C.y, c.z - C.z }, q.ramp, p.lit);
            for (int k = 0; k < n; k++) ix[k] = (uint8_t)(k + n);
            addFace(s, ix, n, ez, { c.x + C.x, c.y + C.y, c.z + C.z }, q.ramp, p.lit);
        }
    }
#if CHGAME_DEBUG
    if (gunFaces > mostFaces) mostFaces = gunFaces;
    if (used > mostCorners) mostCorners = used;
#endif
    V t = turnV(0, g.tipY, g.tipZ);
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

void fillTri(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t c) {
    if (y1 < y0) { int t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    if (y2 < y0) { int t = x0; x0 = x2; x2 = t; t = y0; y0 = y2; y2 = t; }
    if (y2 < y1) { int t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    if (y2 <= y0) return;
    int32_t sl = ((x2 - x0) << 12) / (y2 - y0), a = x0 << 12, b, sb;
    int y = y0;
    for (int half = 0; half < 2; half++) {
        int ya = half ? y1 : y0, yb = half ? y2 : y1;
        if (yb == ya) continue;
        sb = (((half ? x2 : x1) - (half ? x1 : x0)) << 12) / (yb - ya); b = (half ? x1 : x0) << 12;
        for (; y < yb; y++, a += sl, b += sb) {
            if (y >= VH) return;
            if (y < 0) continue;
            int l = (a < b ? a : b) >> 12, r = (a < b ? b : a) >> 12;
            gfx_hline(l, y, r - l + 1, c);
        }
    }
}
