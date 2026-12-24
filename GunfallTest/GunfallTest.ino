// GUNFALL SPEED TEST: can a CHGame draw the mockup's 3D guns live?
//
// Walk round a room with six of the mockup's guns and shoot three monsters.
// The bottom lines show what a frame costs, in milliseconds. There is no
// frame limit; the game itself always runs at 60 steps a second.
#include "Common.h"
#include <stdio.h>

static const uint16_t COLOURS[16] = { 0x112, 0x146, 0x5BB, 0x632, 0x953, 0x633, 0xB53, 0xFA5,
                                      0xFFD, 0x5D5, 0x48F, 0xB5F, 0xFC2, 0xE35, 0x89A, 0x445 };
AUDIO_STEPS(S_PISTOL)  = { AUDIO_STEP(900, 200, 60) };
AUDIO_STEPS(S_SMG)     = { AUDIO_STEP(1100, 300, 35) };
AUDIO_STEPS(S_RIFLE)   = { AUDIO_STEP(800, 160, 60) };
AUDIO_STEPS(S_SHOTGUN) = { AUDIO_STEP(400, 60, 130) };
AUDIO_STEPS(S_SNIPER)  = { AUDIO_STEP(2400, 80, 220) };
AUDIO_STEPS(S_LAUNCH)  = { AUDIO_STEP(200, 500, 90) };
AUDIO_STEPS(S_BOOM)    = { AUDIO_STEP(300, 40, 300) };
AUDIO_STEPS(S_CLICK)   = { AUDIO_STEP(1800, 0, 20) };
const audio::Effect SOUNDS[] = { AUDIO_EFFECT(S_PISTOL, 3), AUDIO_EFFECT(S_SMG, 3), AUDIO_EFFECT(S_RIFLE, 3), AUDIO_EFFECT(S_SHOTGUN, 4),
                                 AUDIO_EFFECT(S_SNIPER, 4), AUDIO_EFFECT(S_LAUNCH, 4), AUDIO_EFFECT(S_BOOM, 5), AUDIO_EFFECT(S_CLICK, 1) };
enum { FX_BOOM = 6, FX_CLICK = 7 };

static uint32_t t60;                        // steps since the start
static uint8_t gun, mode;                   // GUNS[]; what START has switched off
static int32_t kick, sway;                  // 1/4096
static uint16_t lastA;
static int cyc = 999, flash, reload, showT, coolT, ammo, blastSeed, shake;
static bool walking;
static const uint8_t RELOAD[6] = { 56, 72, 84, 92, 96, 128 };      // by family: pistol .. launcher
static const uint8_t HOT[5][4] = { { 8, 12, 7, 13 }, { 8, 12, 7, 13 }, { 8, 12, 2, 10 }, { 8, 2, 10, 1 }, { 8, 12, 9, 1 } };

struct Mob { int32_t x, y; int16_t hp, dead; uint8_t kind, el, elT, hurt; } mob[3];
struct Bit { uint16_t x, y; int16_t z, vx, vy, vz; uint8_t c, t; } bits[28];
struct Boom { int32_t x, y; uint8_t t, T, r, el; } boom[4];
static struct { int32_t x, y; uint16_t a; uint8_t t, el; } ball;
static struct { int32_t x, y; uint8_t t, el; } trail;

static void burst(int32_t x, int32_t y, int z, int n, const uint8_t *c, int sp) {
    for (Bit &b : bits) {
        if (!n) return;
        if (b.t) continue;
        uint16_t a = (uint16_t)fx::rnd();
        int v = fx::rndRange(sp / 4, sp);
        b = { (uint16_t)x, (uint16_t)y, (int16_t)z, (int16_t)(cos14(a) * v >> 14), (int16_t)(sin14(a) * v >> 14), (int16_t)fx::rndRange(0, sp + sp / 2),
              c[fx::rndRange(0, 4)], (uint8_t)fx::rndRange(24, 60) };
        n--;
    }
}
static void addBoom(int32_t x, int32_t y, int T, int r, int el) {
    for (Boom &b : boom) if (!b.t) { b = { x, y, (uint8_t)T, (uint8_t)T, (uint8_t)r, (uint8_t)el }; return; }
}
static void hit(Mob &m, int d, int el) {
    if (m.dead) return;
    m.hp -= (int16_t)d; m.hurt = 5;
    if (el) { m.el = (uint8_t)el; m.elT = 160; }
    burst(m.x, m.y, 1800, 4, HOT[el], 110);
    if (m.hp > 0) return;
    m.dead = 130;
    burst(m.x, m.y, 1600, 22, HOT[m.el], m.kind == 2 ? 260 : 190);
    addBoom(m.x, m.y, 24, m.kind == 2 ? 24 : 12, m.el);
    shake = m.kind == 2 ? 6 : 3;
    audio::sfx(FX_BOOM);
}
static bool open(int32_t x, int32_t y) {
    const int R = 900;
    return !mapAt(x - R >> 12, y - R >> 12) && !mapAt(x + R >> 12, y - R >> 12) && !mapAt(x - R >> 12, y + R >> 12) && !mapAt(x + R >> 12, y + R >> 12);
}
static int far(int32_t dx, int32_t dy) { dx = abs(dx); dy = abs(dy); return dx > dy ? dx + dy * 3 / 8 : dy + dx * 3 / 8; }
static bool sees(int32_t x, int32_t y) {
    for (int i = 1; i < 40; i++) if (mapAt(px + (x - px) / 40 * i >> 12, py + (y - py) / 40 * i >> 12)) return false;
    return true;
}
static void pick(uint8_t g) { gun = g; ammo = GUNS[g].mag; reload = 0; showT = 68; kick = 0; cyc = 999; flash = 0; }

static void explode() {
    addBoom(ball.x, ball.y, 32, 34, ball.el);
    burst(ball.x, ball.y, 1600, 30, HOT[ball.el], 300);
    shake = 8; audio::sfx(FX_BOOM);
    for (Mob &m : mob) if (far(m.x - ball.x, m.y - ball.y) < 8600) hit(m, 80, ball.el);
}
static void fire() {
    const Gun &g = GUNS[gun];
    if (reload || coolT > 0 || showT > 20) return;
    if (!ammo) { reload = RELOAD[g.fam]; return; }
    ammo--; coolT = g.rate; flash = 10; kick = 4096; cyc = 0; blastSeed = fx::rnd() & 0xFFFF;
    static const uint8_t SH[6] = { 2, 1, 2, 5, 5, 6 };
    shake = SH[g.fam];
    audio::sfx(g.fam);
    int ca = cos14(pa), sa = sin14(pa);
    if (g.fam == 5) { ball.x = px + (ca >> 3); ball.y = py + (sa >> 3); ball.a = pa; ball.t = 120; ball.el = g.el; }
    else {
        Mob *best = nullptr;
        int bz = colD[64];
        for (Mob &m : mob) {
            int sx, z;
            if (m.dead || !project(m.x, m.y, sx, z)) continue;
            if (z < bz && abs(sx - 64) < 3 + (m.kind == 2 ? 100000 : 70000) / z) { best = &m; bz = z; }
        }
        trail = { px + (ca >> 4) * (bz >> 4) / 64, py + (sa >> 4) * (bz >> 4) / 64, 8, g.el };
        if (best) hit(*best, g.fam == 3 ? 60 : g.dmg, g.el);
        else burst(trail.x - (ca >> 6), trail.y - (sa >> 6), 2000, 5, HOT[g.el], 90);
    }
    if (!ammo) reload = RELOAD[g.fam] + 16;
}

static void step(uint8_t held, uint8_t hits) {              // 1/60 s
    t60++;
    bool strafe = held & B_BUTTON;
    if (!strafe) { if (held & LEFT_BUTTON) pa -= 290; if (held & RIGHT_BUTTON) pa += 290; }
    int v = held & UP_BUTTON ? 145 : held & DOWN_BUTTON ? -105 : 0;
    int s = strafe ? (held & RIGHT_BUTTON ? 115 : held & LEFT_BUTTON ? -115 : 0) : 0;
    int ca = cos14(pa), sa = sin14(pa), dx = (ca * v - sa * s) >> 14, dy = (sa * v + ca * s) >> 14;
    if (open(px + dx, py)) px += dx;
    if (open(px, py + dy)) py += dy;
    walking = v || s;
    sway += (((int16_t)(pa - lastA) * 6) - sway) >> 3; lastA = pa;      // about +-1700 at a full turn
    kick = kick * 3662 >> 12;
    if (cyc < 999) cyc++;
    if (flash) flash--;
    if (showT) showT--;
    if (coolT > 0) coolT--;
    if (shake && (t60 & 1)) shake--;
    if (trail.t) trail.t--;
    if (reload && !--reload) ammo = GUNS[gun].mag;
    if (hits & SELECT_BUTTON) { pick((gun + 1) % 6); audio::sfx(FX_CLICK); }
    if (hits & START_BUTTON) { mode = (mode + 1) % 3; audio::sfx(FX_CLICK); }
    if (held & A_BUTTON) fire();

    for (int i = 0; i < 3; i++) {
        Mob &m = mob[i];
        if (m.dead) {
            if (!--m.dead) {                                // back at the far end of the room
                // The farthest place you could see it from.
                static const uint8_t AT[8][2] = { { 13, 5 }, { 2, 9 }, { 13, 13 }, { 9, 2 }, { 2, 5 }, { 13, 9 }, { 5, 13 }, { 8, 9 } };
                int k = 0, bd = 0;
                for (int j = 0; j < 8; j++) { int X = AT[j][0] * 4096 + 2048, Y = AT[j][1] * 4096 + 2048, d = far(X - px, Y - py) + (sees(X, Y) ? 100000 : 0); if (d > bd) { bd = d; k = j; } }
                m.x = AT[k][0] * 4096 + 1300 + i * 700; m.y = AT[k][1] * 4096 + 2048; m.hp = m.kind == 2 ? 240 : 60; m.el = 0;
            }
            continue;
        }
        if (m.hurt) m.hurt--;
        if (m.elT && !--m.elT) m.el = 0;
        if (m.el == 1 && m.elT % 40 == 0) hit(m, 6, 0);
        int ex = px - m.x, ey = py - m.y, d = far(ex, ey), sp = m.kind == 0 ? 52 : m.kind == 1 ? 40 : 30;
        if (m.el == 3) sp /= 3;
        if (m.el == 2 && (t60 & 16)) sp = 0;
        if (d > (m.kind == 1 ? 14000 : 7000)) {
            int mx = ex / 16 * sp / (d / 16 + 1), my = ey / 16 * sp / (d / 16 + 1);
            if (open(m.x + mx, m.y)) m.x += mx;
            if (open(m.x, m.y + my)) m.y += my;
        }
    }
    if (ball.t) {
        ball.t--;
        for (int k = 0; k < 3 && ball.t; k++) {
            ball.x += cos14(ball.a) >> 6; ball.y += sin14(ball.a) >> 6;
            bool h = mapAt(ball.x >> 12, ball.y >> 12);
            for (Mob &m : mob) h |= !m.dead && far(m.x - ball.x, m.y - ball.y) < 1900;
            if (h) { ball.x -= cos14(ball.a) >> 5; ball.y -= sin14(ball.a) >> 5; ball.t = 0; explode(); }
        }
        if (t60 & 1) burst(ball.x, ball.y, 1700, 1, HOT[ball.el], 40);
    }
    for (Bit &b : bits) if (b.t) {
        b.t--; b.x += b.vx; b.y += b.vy; b.z += b.vz; b.vz -= 6;
        if (b.z < 0) { b.z = 0; b.vz = (int16_t)(-b.vz * 2 / 5); b.vx = (int16_t)(b.vx * 3 / 4); b.vy = (int16_t)(b.vy * 3 / 4); }
    }
    for (Boom &b : boom) if (b.t) b.t--;
}

// A spiky blast: layers of a star, each a ring of triangles.
static void star(int x, int y, int r, int el, uint16_t seed, int layers, int wide = 256) {
    if (r < 2) return;
    int n = 7 + (seed & 3);
    static const uint16_t SC[4] = { 256, 222, 174, 108 };
    for (int l = 0; l < layers; l++) {
        int R = r * SC[l] >> 8;
        uint8_t c = HOT[el][3 - l];
        uint16_t st = (uint16_t)(65536 / n), a = seed;
        int q = R * 115 >> 8, vx = x + (cos14(a) * q >> 14) * wide / 256, vy = y + (sin14(a) * q >> 14);
        for (int i = 0; i < n; i++) {
            uint16_t m = (uint16_t)(a + st / 2), e = (uint16_t)(a + st);
            int tip = R * (190 + (int)((seed * (i + 3) * 7u >> 4) & 63)) >> 8;
            int wx = x + (cos14(e) * q >> 14) * wide / 256, wy = y + (sin14(e) * q >> 14);
            fillTri(vx, vy, x + (cos14(m) * tip >> 14) * wide / 256, y + (sin14(m) * tip >> 14), wx, wy, c);
            fillTri(x, y, vx, vy, wx, wy, c);
            vx = wx; vy = wy; a = e;
        }
    }
}
static void bolt(int x0, int y0, int x1, int y1, uint8_t c, int am) {
    int x = x0, y = y0;
    for (int i = 1; i <= 6; i++) {
        int X = x0 + (x1 - x0) * i / 6, Y = y0 + (y1 - y0) * i / 6;
        if (i < 6) { X += fx::rndRange(-am, am + 1); Y += fx::rndRange(-am, am + 1); }
        gfx_line(x, y + 1, X, Y + 1, c); gfx_line(x, y, X, Y, 8);
        x = X; y = Y;
    }
}

// How the gun is held: the mockup's moves, in 1/16 units and 65536ths of a turn.
static int bump(int c, int a, int b) { return c < a || c > b ? 0 : sin14((uint16_t)((c - a) * 32768 / (b - a))); }     // 0..16384
static uint16_t ease(int u) { return (uint16_t)((int64_t)u * u * (3 * 4096 - 2 * u) >> 24); }                       // 0..4096
static void holdGun(Pose &p) {
    const Gun &g = GUNS[gun];
    int F = g.fam, R = (const int[]){ 141, 56, 90, 230, 256, 256 }[F], bob = walking ? 1 : 0;
    memset(&p, 0, sizeof p);
    int k = kick, ya = (F == 4 ? -2086 : -520) - sway * 3, pi = k * R / 256 * 5736 >> 12, ro = -sway * 4;
    p.x = (F == 5 ? 144 : F == 4 ? 176 : 106) + (cos14((uint16_t)(t60 * 780)) >> 11) * bob + (sway >> 5);
    int b = sin14((uint16_t)(t60 * 780));
    p.y = (F == 5 ? -150 : -122) - (b < 0 ? -b : b) * 13 * bob / 16384 + (sin14((uint16_t)(t60 * 260)) >> 12);
    p.z = (F == 5 ? 336 : 240) - (k * R / 256 * 96 >> 12);
    if (F == 0) p.tag[1].z = (int16_t)(-64 * k >> 12);
    if (F == 1) { p.tag[1].z = (int16_t)(-48 * k >> 12); ro += fx::rndRange(-600, 601) * k >> 12; }
    if (F == 3) { int q = bump(cyc, 10, 34); p.tag[3].z = (int16_t)(-96 * q >> 14); pi += 2300 * q >> 14; ro -= 3650 * q >> 14; }
    if (F == 4) { int q = bump(cyc, 14, 48); p.tag[4] = { (int16_t)(19 * q >> 14), (int16_t)(24 * q >> 14), (int16_t)(-96 * q >> 14), 0 }; ro += 5200 * q >> 14; ya += 1250 * q >> 14; }
    if (F == 5) p.tag[5].rot = (uint16_t)(cyc < 28 ? ease(cyc * 4096 / 28) * 10923 >> 12 : 0);
    if (reload && reload <= RELOAD[F]) {
        int u = 4096 - reload * 4096 / RELOAD[F], e = sin14((uint16_t)(u * 8));
        int dr = u < 2048 ? -(u > 490 ? u - 490 : 0) : -(u < 3600 ? 3600 - u : 0);
        dr = dr * 832 >> 12;
        auto E = [e](int v) { return v * e >> 14; };
        if (F == 0) { pi += ease(u) * 16; p.y += E(32); p.z += E(64); }
        if (F == 1) { ro -= E(11470); ya -= E(5215); p.y += E(48); p.z += E(48); p.tag[2].y = (int16_t)dr; }
        if (F == 2) { ya -= E(9900); ro += E(3650); p.x += E(48); p.y += E(32); p.z += E(80); p.tag[2].y = (int16_t)dr; }
        if (F == 3) { pi += E(5736); ro -= E(6258); p.y += E(32); p.z += E(48); p.tag[3].z = (int16_t)(-abs(sin14((uint16_t)(u * 32)) * 96 >> 14)); }
        if (F == 4) { ya -= E(8344); ro += E(4172); p.x += E(64); p.y += E(16); p.z += E(128); int q = abs(sin14((uint16_t)(u * 16)));
                      p.tag[4] = { (int16_t)(19 * q >> 14), (int16_t)(24 * q >> 14), (int16_t)(-96 * q >> 14), 0 }; p.tag[2].y = (int16_t)dr; }
        if (F == 5) { ya -= E(10950); pi += E(2608); p.x += E(64); p.y += E(48); p.z += E(160); p.tag[5] = { (int16_t)-E(80), (int16_t)-E(48), 0, (uint16_t)(u * 48) }; }
    }
    if (showT) {
        int u = 4096 - showT * 4096 / 68, e = sin14((uint16_t)(u * 8));
        ya += ease(u) * 16; p.x -= 80 * e >> 14; p.y += 64 * e >> 14; p.z += (F == 5 ? 256 : F == 4 ? 416 : 192) * e >> 14;
    }
    p.yaw = (uint16_t)ya; p.pitch = (uint16_t)pi; p.roll = (uint16_t)ro;
    p.lit = flash > 5 ? 1 : 0;
}

static void drawMobs() {
    int8_t o[3] = { 0, 1, 2 };
    int sx[3], z[3];
    bool on[3];
    for (int i = 0; i < 3; i++) { on[i] = !mob[i].dead && project(mob[i].x, mob[i].y, sx[i], z[i]); if (!on[i]) z[i] = 0; }
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2 - i; j++) if (z[o[j]] < z[o[j + 1]]) { int8_t t = o[j]; o[j] = o[j + 1]; o[j + 1] = t; }
    for (int8_t i : o) if (on[i]) {
        drawMob(mob[i].kind, sx[i], z[i], mob[i].el, mob[i].hurt, t60);
        int x = sx[i], full = mob[i].kind == 2 ? 240 : 60, y = HZ - 170000 / z[i];
        if ((unsigned)x < 128 && colD[x] > z[i] && mob[i].hp < full && y > 1) { gfx_fillRect(x - 9, y, 18, 3, 0); gfx_fillRect(x - 8, y + 1, 1 + 15 * mob[i].hp / full, 1, 13); }
    }
}
static bool spot(int32_t x, int32_t y, int h, int &X, int &Y, int &z) {       // h: height off the floor, 1/4096 tiles
    if (!project(x, y, X, z)) return false;
    Y = HZ + (1802 - h) * 88 / z;
    return (unsigned)X < 128 && colD[X] > z - 1500;
}
static void drawFx() {
    int X, Y, z;
    for (Boom &b : boom) if (b.t && spot(b.x, b.y, 1720, X, Y, z)) {
        int u = 256 - b.t * 256 / b.T, r = b.r * 18000 / z * (90 + fx::ease(fx::OUT_CUBIC, u, 256) * 166 / 256) / 256;
        star(X, Y, r > 70 ? 70 : r, b.el, (uint16_t)(b.x * 37 + (b.t >> 2) * 9973), b.t > 10 ? 4 : 2);
    }
    for (Bit &b : bits) if (b.t && spot(b.x, b.y, b.z, X, Y, z)) {
        int w = 9000 / z;
        w = w < 1 ? 1 : w > 5 ? 5 : w;
        if (Y >= 0 && Y < VH - w) gfx_fillRect(X, Y, w, w, b.c);
    }
    if (ball.t && spot(ball.x, ball.y, 1720, X, Y, z)) { int r = 65000 / z; star(X, Y, r > 26 ? 26 : r + 2, ball.el, (uint16_t)(t60 * 7919), 4); }
}
static void drawBlast() {
    const Gun &g = GUNS[gun];
    int tx, ty, X, Y, z;
    gunTip(tx, ty);
    if (trail.t && g.fam != 5 && project(trail.x, trail.y, X, z)) {
        Y = HZ + 8192 / z;
        if (g.el == 2) bolt(tx, ty, X, Y, 2, 6);
        else { uint8_t c = HOT[g.el][trail.t > 4 ? 0 : 1]; gfx_line(tx, ty, X, Y, c); gfx_line(tx + 1, ty, X, Y, c); if (g.fam == 4) { gfx_line(tx, ty + 1, X, Y, HOT[g.el][1]); gfx_line(tx - 1, ty, X, Y, HOT[g.el][2]); } }
    }
    if (!flash) return;
    static const uint8_t R[6] = { 27, 24, 28, 38, 34, 58 }, S[11] = { 0, 90, 154, 190, 218, 236, 246, 255, 255, 243, 210 };
    int r = R[g.fam] * S[flash] >> 8;
    star(tx, ty, r, g.el, (uint16_t)(blastSeed + (flash >> 1) * 7000), flash > 4 ? 4 : 2, g.fam == 4 ? 435 : g.fam == 3 ? 320 : 256);
    if (g.el == 2) for (int i = 0; i < 3; i++) { uint16_t a = (uint16_t)fx::rnd(); bolt(tx, ty, tx + (cos14(a) * r * 3 >> 15), ty + (sin14(a) * r * 5 >> 16), 2, 4); }
}

// The numbers. Averages over the last half second; MAX is the worst frame of the last two.
static uint32_t sum[6], n, worst, shown[7], worstShown, since, worstAt;
static char *put1(char *b, uint32_t us) {                   // 12345 us -> "12.3"
    uint32_t v = (us + 50) / 100;
    if (v > 999) v = 999;
    if (v >= 100) *b++ = (char)('0' + v / 100);
    *b++ = (char)('0' + v / 10 % 10); *b++ = '.'; *b++ = (char)('0' + v % 10); *b = 0;
    return b;
}
static void label(int x, int y, const char *n, uint32_t us, uint8_t c) {
    char b[8];
    put1(b, us);
    text35(x + text35(x, y, n, 14) + 1, y, b, c);
}
static void hud() {
    gfx_fillRect(0, VH, 128, 22, 0);
    char b[8];
    uint32_t fps = shown[0] ? (1000000 + shown[0] / 2) / shown[0] : 0;
    int i = 0;
    if (fps >= 100) b[i++] = (char)('0' + fps / 100 % 10);
    b[i++] = (char)('0' + fps / 10 % 10); b[i++] = (char)('0' + fps % 10); b[i] = 0;
    text35(text35(2, VH + 2, "FPS ", 14) + 2, VH + 2, b, fps >= 30 ? 9 : 13);
    label(38, VH + 2, "MS ", shown[0], 8);
    label(80, VH + 2, "WORST ", worstShown, worstShown < 33400 ? 9 : 13);
    label(2, VH + 9, "WALL ", shown[1], 8); label(42, VH + 9, "MOB ", shown[2], 8); label(80, VH + 9, "GUN ", shown[3], 12);
    label(2, VH + 16, "FX ", shown[4], 8);
    label(34, VH + 16, "TURN ", shown[5], 8);
    const char *m = mode == 0 ? "" : mode == 1 ? "GUN OFF" : "MOBS OFF";
    if (mode) text35(126 - text35Width(m), VH + 16, m, 13);
    else {
        char a[12]; int k = 0;
        if (reload) memcpy(a, "RELOAD", 7);
        else { if (ammo > 9) a[k++] = (char)('0' + ammo / 10); a[k++] = (char)('0' + ammo % 10); a[k++] = '/'; int q = GUNS[gun].mag; if (q > 9) a[k++] = (char)('0' + q / 10); a[k++] = (char)('0' + q % 10); a[k] = 0; }
        text35(126 - text35Width(a), VH + 16, a, reload ? 13 : 8);
    }
    if (showT) { const char *s = GUNS[gun].name; static const uint8_t RC[5] = { 8, 9, 10, 11, 12 }; int w = text35Width(s) + 6; gfx_fillRect(64 - w / 2, 2, w, 9, 0); text35(67 - w / 2, 4, s, RC[GUNS[gun].rarity]); }
}

#if CHGAME_DEBUG
static bool hook(char c, const char *) {                    // G: the most faces and corners a gun has needed
    if (c != 'G') return false;
    extern uint16_t mostFaces, mostCorners, lost;
    char b[64];
    snprintf(b, sizeof b, "faces=%d corners=%d lost=%d gun=%d", mostFaces, mostCorners, lost, gun);
    dbg::print(b); dbg::print("\n");
    return true;
}
#endif

void setup() {
    chgame.boot();
    dbg::begin("GFTS 1");
    gfx_begin(GFX_DIV2, GFX_12BPP);
    pal::init(COLOURS);
    pal::setCycling(false);
    audio::begin(SOUNDS, sizeof SOUNDS / sizeof SOUNDS[0]);
    chgame.setFrameRate(250);                               // as fast as it will go
    px = 5 * 4096 + 2048; py = 5 * 4096 + 2048; pa = 65000; lastA = pa;
    static const uint8_t AT[3][2] = { { 9, 5 }, { 12, 5 }, { 14, 5 } };
    for (int i = 0; i < 3; i++) { mob[i].kind = (uint8_t)i; mob[i].x = AT[i][0] * 4096 + 1000; mob[i].y = AT[i][1] * 4096 + 1500 + i * 500; mob[i].hp = i == 2 ? 240 : 60; }
    pick(0);
    castWalls();
#if CHGAME_DEBUG
    dbg::hook = hook;
#endif
}

void loop() {
    static uint32_t last, owed;
    static uint8_t pend;
    dbg::poll();
    if (!chgame.nextFrame()) return;
    chgame.pollButtons();
    dbg::markUpdateStart();
    uint32_t t0 = micros(), el = t0 - last;
    last = t0;
    if (el > 100000) el = 16667;
    owed += el;
    pend |= chgame.justPressedMask();
    // The last frame is still on its way to the screen: use the time.
    for (int i = 0; owed >= 16667 && i < 6; i++) { owed -= 16667; step(chgame.buttons(), pend); pend = 0; }
    audio::update(); pal::tick();
    uint32_t a = micros();
    uint16_t aim = pa;
    if (shake) pa += (uint16_t)fx::rndRange(-70 * shake, 70 * shake + 1);      // the view jolts for this frame
    castWalls();
    uint32_t b = micros();
    Pose p;
    holdGun(p);
    if (mode != 1) gunPrepare(GUNS[gun], p);
    uint32_t c = micros();
    gfx_wait();
    dbg::markRenderStart();
    pal::commit();
    uint32_t d = micros();
    drawWalls();
    uint32_t e = micros();
    if (mode != 2) drawMobs();
    uint32_t f = micros();
    drawFx();
    if (mode != 1) drawBlast();
    uint32_t g = micros();
    if (mode != 1) gunDraw();
    uint32_t h = micros();
    pa = aim;
    if (!reload && !showT) { gfx_pixel(63, HZ - 4, 8); gfx_pixel(63, HZ + 2, 8); gfx_pixel(60, HZ - 1, 8); gfx_pixel(66, HZ - 1, 8); }
    hud();
    dbg::markRenderEnd();
    gfx_flushAsync();
    sum[0] += el; sum[1] += b - a + e - d; sum[2] += f - e; sum[3] += h - g; sum[4] += g - f; sum[5] += c - b; n++;
    if (el > worst) worst = el;
    if (t0 - since > 500000) { for (int i = 0; i < 6; i++) { shown[i] = sum[i] / n; sum[i] = 0; } n = 0; since = t0; if (worst > worstShown) { worstShown = worst; worstAt = t0; } }
    if (t0 - worstAt > 2000000) { worstShown = worst; worst = 0; worstAt = t0; }
}
