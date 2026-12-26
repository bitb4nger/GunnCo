// GUNN CO.: a loot shooter for the CHGame. You test the products.
//
//   GunnCo.ino  the game: moving, shooting, monsters, loot, waves, screens
//   Arms.cpp    the catalogue: a gun's name and numbers from a 32-bit roll
//   Gun3D.cpp   its 3D model, turned and drawn live; the blasts
//   World.cpp   the canyon and the monsters
//   Link.cpp    the radio, for two players
// The game runs at 60 steps a second however fast it draws.
#include "Common.h"
#include "Link.h"
#include <stdio.h>

// Each site's sky, floor and walls are the first eight colours; the rest never change.
static const uint16_t SITE_C[SITES][8] = {
    { 0x112, 0x146, 0x5BB, 0x632, 0x953, 0x633, 0xB53, 0xFA5 },     // canyon
    { 0x112, 0x235, 0x79B, 0x346, 0x57A, 0x346, 0x68A, 0xCEF },     // cold storage
    { 0x102, 0x204, 0x628, 0x213, 0x437, 0x424, 0x84A, 0xF9B },     // night shift
    { 0x111, 0x743, 0xEA5, 0x333, 0x565, 0x442, 0x885, 0xDC8 } };   // parking lot
static const char *const SITE_N[SITES] = { "SITE 1: THE CANYON", "SITE 2: COLD STORAGE", "SITE 3: NIGHT SHIFT", "SITE 4: PARKING LOT" };
static uint16_t colours[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0xFFD, 0x5D5, 0x48F, 0xB5F, 0xFC2, 0xE35, 0x89A, 0x445 };
AUDIO_STEPS(S_PISTOL)  = { AUDIO_STEP(900, 200, 60) };
AUDIO_STEPS(S_SMG)     = { AUDIO_STEP(1100, 300, 35) };
AUDIO_STEPS(S_RIFLE)   = { AUDIO_STEP(800, 160, 60) };
AUDIO_STEPS(S_SHOTGUN) = { AUDIO_STEP(400, 60, 130) };
AUDIO_STEPS(S_SNIPER)  = { AUDIO_STEP(2400, 80, 220) };
AUDIO_STEPS(S_LAUNCH)  = { AUDIO_STEP(200, 500, 90) };
AUDIO_STEPS(S_BOOM)    = { AUDIO_STEP(300, 40, 300) };
AUDIO_STEPS(S_CLICK)   = { AUDIO_STEP(1800, 0, 20) };
AUDIO_STEPS(S_HURT)    = { AUDIO_STEP(160, 60, 90) };
AUDIO_STEPS(S_TAKE)    = { AUDIO_STEP(900, 1800, 50), AUDIO_STEP(2400, 0, 50) };
AUDIO_STEPS(S_RARE)    = { AUDIO_STEP(1300, 0, 60), AUDIO_STEP(1700, 0, 60), AUDIO_STEP(2600, 0, 160) };
AUDIO_STEPS(S_LEVEL)   = { AUDIO_STEP(1000, 0, 70), AUDIO_STEP(1500, 0, 70), AUDIO_STEP(2000, 0, 140) };
AUDIO_STEPS(S_DEAD)    = { AUDIO_STEP(700, 80, 700) };
AUDIO_STEPS(S_POP)     = { AUDIO_STEP(500, 90, 90) };
const audio::Effect SOUNDS[] = { AUDIO_EFFECT(S_PISTOL, 3), AUDIO_EFFECT(S_SMG, 3), AUDIO_EFFECT(S_RIFLE, 3), AUDIO_EFFECT(S_SHOTGUN, 4),
    AUDIO_EFFECT(S_SNIPER, 4), AUDIO_EFFECT(S_LAUNCH, 4), AUDIO_EFFECT(S_BOOM, 5), AUDIO_EFFECT(S_CLICK, 1), AUDIO_EFFECT(S_HURT, 5),
    AUDIO_EFFECT(S_TAKE, 6), AUDIO_EFFECT(S_RARE, 7), AUDIO_EFFECT(S_LEVEL, 7), AUDIO_EFFECT(S_DEAD, 9), AUDIO_EFFECT(S_POP, 4) };
enum { FX_BOOM = 6, FX_CLICK, FX_HURT, FX_TAKE, FX_RARE, FX_LEVEL, FX_DEAD, FX_POP };

enum Screen : uint8_t { TITLE, PLAY, PAUSE, DEAD, BENEFITS, DOWN, LOBBY };     // down: a coworker can help
enum Kind : uint8_t { GNASH, EYE, BRUTE, INTERN, MANAGER, COWORKER };     // an intern is mostly dynamite
static Screen screen;
static bool numbers;                        // the speed numbers (SELECT while paused)
static uint32_t t60;                        // steps since the start

// You.
static Gun guns[2], nearG;                  // what you carry; the loot you're looking at
static uint8_t cur;
static int8_t nearL = -1;                   // which loot that is
static int16_t hp, shield, shieldWait;      // shield: 0-500
static uint16_t xp, kills;
static uint8_t level, wave, best, site;
static uint8_t reserve;                     // monsters of this wave still to come
// Employee benefits: one of three after every third wave.
enum Perk : uint8_t { PAY, DENTAL, COFFEE, SHOES, HAT, DISCOUNT };
static uint8_t perk[6], offer[3], pickd;
static const char *const PERK_N[6] = { "OVERTIME PAY", "DENTAL PLAN", "MORE COFFEE", "COMFY SHOES", "HARD HAT", "STAFF DISCOUNT" };
static const char *const PERK_D[6] = { "15% MORE DAMAGE", "25 MORE HEALTH", "FASTER RELOADS", "FASTER WALKING", "20 MORE SHIELD", "BETTER LOOT" };
static int16_t gap, deadT;                  // gap: steps to the next wave, 0 while one is on
static bool leaving;                        // that gap ends in a new site; deadT: steps since you went down
static const char *msg;
static uint8_t msgT, msgC, hurtT, shake;
// The gun in your hands.
static int32_t kick, sway;
static uint16_t lastA, blastSeed;
static uint16_t cyc = 999;
static uint8_t flash, reload, showT, swapT;
static int8_t coolT;
static bool walking;
static const uint8_t RELOAD[6] = { 56, 72, 84, 92, 96, 128 };

struct Mob { uint16_t x, y; int16_t hp, full; uint8_t kind, el, elT, hurt, cool, round; bool on, sees; };
struct Bit { uint16_t x, y; int16_t z, vx, vy, vz; uint8_t c, t; };
struct Boom { uint16_t x, y; uint8_t t, T, r, el; };
struct Loot { uint32_t seed; uint16_t x, y; uint8_t lv, rarity; bool on; };
struct Pop { uint16_t x, y, n; uint8_t c, t; };
struct Ball { uint16_t x, y, a; uint8_t t; };
static const int MOBS = 5;
static Mob mob[MOBS];
static Bit bits[20];
static Boom boom[4];
static Loot loot[5];
static Pop pops[5];
static Ball ball[2];
static struct { uint16_t x, y; uint8_t t; } trail;
static struct { uint16_t x, y; uint8_t t; } arc;           // shock or gossip, from the monster hit to the next
static struct { uint16_t x, y, tx, ty; uint8_t t, hurt; } spit;    // a monster's shot: it goes where you were
static struct { uint16_t x, y; bool on; } mug;             // coffee: health

// Two players. The host's console runs the monsters and the waves; each runs
// its own player, guns, loot and benefits. See net(), below.
static bool linked, guest;
static bool theirs;                         // the hit being dealt with is the coworker's
static bool picked;                         // your benefit, while the coworker chooses
enum : uint8_t { F_FIRE = 1, F_DOWN = 2, F_PICKED = 4, F_PAUSE = 8, F_BENEFITS = 16, F_LEAVING = 32, F_BYE = 64, F_BUSY = 128 };     // busy: shooting
static struct { uint16_t x, y; uint8_t tx, ty, flags, up; } mate;      // tx, ty: where it was last heard to be; up: when down, how nearly up again
static uint8_t gens, gone, run;             // a bit a monster: which of its slot's; killed here, not yet there. run: which game
static uint8_t hurtMate, spitN, spitOf, revive;     // the host's count of harm done to the guest; its monsters' shots, and whose
static uint16_t dealt[5];                   // guest: harm done to each slot, ever. Host: how much of that is in
static uint16_t nonce, mateNonce, heardAt;
static const uint8_t UP = 180;                      // three seconds beside you
static bool mateUp() { return linked && !(mate.flags & F_DOWN); }

static int fullHp() { return 100 + 25 * perk[DENTAL]; }
static int fullShield() { return 500 + 200 * perk[HAT]; }
static void heal(int n) { hp = (int16_t)(hp + n > fullHp() ? fullHp() : hp + n); }
static void say(const char *m, uint8_t c, uint8_t t = 130) { msg = m; msgC = c; msgT = t; }
static int far(int32_t dx, int32_t dy) { dx = abs(dx); dy = abs(dy); return dx > dy ? dx + dy * 3 / 8 : dy + dx * 3 / 8; }
static bool beside() { return far(mate.x - px, mate.y - py) < 6000; }
static bool sees(int32_t x, int32_t y, int32_t X, int32_t Y) {
    int n = far(x - X, y - Y) / 900 + 1;
    int32_t sx = (x - X) / n, sy = (y - Y) / n;
    for (int i = 1; i < n; i++) if (mapAt((X + sx * i) >> 12, (Y + sy * i) >> 12)) return false;
    return true;
}
static bool open(int32_t x, int32_t y) {
    const int R = 900;
    return !mapAt((x - R) >> 12, (y - R) >> 12) && !mapAt((x + R) >> 12, (y - R) >> 12) && !mapAt((x - R) >> 12, (y + R) >> 12) && !mapAt((x + R) >> 12, (y + R) >> 12);
}
static void burst(int x, int y, int z, int n, const uint8_t *c, int sp) {
    for (Bit &b : bits) {
        if (!n) return;
        if (b.t) continue;
        uint16_t a = (uint16_t)fx::rnd();
        int v = fx::rndRange(sp / 4, sp);
        b = { (uint16_t)x, (uint16_t)y, (int16_t)z, (int16_t)(cos14(a) * v >> 14), (int16_t)(sin14(a) * v >> 14), (int16_t)fx::rndRange(0, sp + sp / 2),
              c[fx::rndRange(0, 4)], (uint8_t)fx::rndRange(24, 56) };
        n--;
    }
}
static void addBoom(int x, int y, int T, int r, int el) {
    Boom *o = &boom[0];
    for (Boom &b : boom) if (b.t < o->t) o = &b;
    *o = { (uint16_t)x, (uint16_t)y, (uint8_t)T, (uint8_t)T, (uint8_t)r, (uint8_t)el };
}
static void jolt(int s) { if (shake < s) shake = (uint8_t)s; }
static void addPop(const Mob &m, int n, uint8_t c) {
    Pop *o = &pops[0];
    for (Pop &p : pops) if (p.t < o->t) o = &p;
    *o = { m.x, m.y, (uint16_t)n, c, 48 };
}
static void drop(int x, int y, uint32_t seed, uint8_t lv) {
    static uint8_t turn;
    Loot *o = nullptr;
    for (Loot &l : loot) if (!l.on) o = &l;
    if (!o) { turn = (uint8_t)((turn + 1) % 5); if (turn == nearL) turn = (uint8_t)((turn + 1) % 5); o = &loot[turn]; }
    Gun g;
    rollGun(g, seed, lv);
    *o = { seed, (uint16_t)x, (uint16_t)y, lv, g.rarity, true };
    if (g.rarity == 3) { say("EPIC PRODUCT RELEASED!", 11); audio::sfx(FX_RARE); }
    if (g.rarity == 4) { say("LEGENDARY PRODUCT RELEASED!", 12, 180); audio::sfx(FX_RARE); }
}

// ---------------------------------------------------------------------------
// Hurting things

static void hit(Mob &m, int d, uint8_t el, uint8_t quirk, uint8_t popC);
static void ouch(int d);
static void kill(Mob &m, uint8_t quirk, int d) {
    m.on = false; kills++;
    int big = m.kind == BRUTE || m.kind == MANAGER;
    burst(m.x, m.y, 1600, big ? 20 : 11, HOT[m.el], big ? 260 : 190);
    addBoom(m.x, m.y, 24, big ? 24 : 12, m.el);
    jolt(big ? 7 : 3); audio::sfx(big ? FX_BOOM : FX_POP);
    if (quirk == THIRSTY) heal(12);
    if (quirk == REFUND) { guns[cur].left = guns[cur].mag; reload = 0; }
    if (m.kind == INTERN) {                                 // takes everybody with it
        addBoom(m.x, m.y, 32, 32, FIRE); jolt(8); audio::sfx(FX_BOOM);
        if (!theirs) for (Mob &o : mob) if (o.on && far(o.x - m.x, o.y - m.y) < 8192) hit(o, 40 + wave * 9, FIRE, NONE, 13);
        if (far(px - m.x, py - m.y) < 6600) ouch(20);
    }
    if (quirk == TANTRUM) {
        addBoom(m.x, m.y, 32, 32, m.el); jolt(7); audio::sfx(FX_BOOM);
        for (Mob &o : mob) if (o.on && far(o.x - m.x, o.y - m.y) < 8192) hit(o, d * 6 / 10, 0, NONE, 12);
    }
    xp += big ? 60 : 14;
    if (xp >= level * 60 && level < 99) { xp -= level * 60; level++; hp = (int16_t)fullHp(); say("PROMOTED! NO RAISE.", 12); audio::sfx(FX_LEVEL); }
    if (big || fx::rndRange(0, 100) < 40) drop(m.x, m.y, findSeed(m.kind == MANAGER ? 4 : big ? 3 : fx::rndRange(0, 100) < 25 * perk[DISCOUNT] ? 2 : 0), (uint8_t)(level + big));
    else if (!mug.on && fx::rndRange(0, 100) < (hp < 50 ? 45 : 15)) mug = { m.x, m.y, true };
}
static void hit(Mob &m, int d, uint8_t el, uint8_t quirk, uint8_t popC) {
    if (!m.on) return;
    if (m.el == ACID && !theirs) d = d * 5 / 4;
    if (quirk == BULLY && m.hp == m.full) d *= 2;
    if (d < 1) d = 1;
    m.hp = (int16_t)(m.hp > d ? m.hp - d : 0); m.hurt = 5;
    addPop(m, d, popC);
    if (el) { m.el = el; m.elT = 160; }
    int i = (int)(&m - mob);
    if (guest) dealt[i] = (uint16_t)(dealt[i] + d + (m.hp ? 0 : m.full / 64 + 1));       // (what the host sent was rounded)
    if (m.hp) return;
    gone |= (uint8_t)(1 << i);
    kill(m, quirk, d);
}
// A product's shot landing: the hit, then whatever spreads from it.
static void strike(Mob &m, int d, const Gun &g) {
    int x = m.x, y = m.y;
    burst(x, y, 1800, 4, HOT[g.el], 110);
    hit(m, d, g.el, g.quirk, g.el ? ELEMENT_C[g.el] : 8);
    if (g.el != SHOCK && g.quirk != GOSSIP) return;
    for (Mob &o : mob) if (o.on && &o != &m && far(o.x - x, o.y - y) < 11500) {
        trail = { (uint16_t)x, (uint16_t)y, trail.t }; arc = { o.x, o.y, 12 };
        hit(o, d / 2, g.el, NONE, g.el ? ELEMENT_C[g.el] : 8);
        return;
    }
}
static int power(int d) { return d * (100 + 15 * perk[PAY]) / 100; }
static void explode(Ball &b) {
    const Gun g = guns[cur];                                // (a copy: a kill can't change it under us)
    b.t = 0;
    addBoom(b.x, b.y, 32, 34, g.el);
    burst(b.x, b.y, 1600, 16, HOT[g.el], 300);
    jolt(8); audio::sfx(FX_BOOM);
    for (Mob &m : mob) { int d = far(m.x - b.x, m.y - b.y); if (m.on && d < 8600) hit(m, power(g.dmg) * (14000 - d) / 14000, g.el, g.quirk, g.el ? ELEMENT_C[g.el] : 8); }
}
static void fire() {
    Gun &g = guns[cur];
    if (reload || coolT > 0 || showT > 20 || swapT) return;
    if (!g.left) { reload = RELOAD[g.fam]; return; }
    g.left--; coolT = (int8_t)(600 / g.rate > 120 ? 120 : 600 / g.rate); flash = 10; kick = 4096; cyc = 0; blastSeed = (uint16_t)fx::rnd();
    static const uint8_t SH[6] = { 2, 1, 2, 5, 5, 6 };
    jolt(SH[g.fam]);
    audio::sfx(g.fam);
    int ca = cos14(pa), sa = sin14(pa);
    if (g.fam == LAUNCHER) {
        for (int i = 0; i < g.pellets; i++) ball[i] = { (uint16_t)(px + (ca >> 4)), (uint16_t)(py + (sa >> 4)), (uint16_t)(pa + (g.pellets > 1 ? i * 1600 - 800 : 0)), 100 };
    } else {
        int sx[MOBS], z[MOBS], got[MOBS] = {};
        for (int i = 0; i < MOBS; i++) if (!mob[i].on || !project(mob[i].x, mob[i].y, sx[i], z[i])) z[i] = 1 << 20;
        int hitZ = colD[64];
        for (int p = 0; p < g.pellets; p++) {
            int x = 64 + (g.spread ? fx::rndRange(-g.spread, g.spread + 1) : 0), b = -1, bz = colD[x];
            for (int i = 0; i < MOBS; i++) if (z[i] < bz && abs(sx[i] - x) < 3 + (mob[i].kind == BRUTE ? 100000 : 70000) / z[i]) { b = i; bz = z[i]; }
            if (b >= 0) got[b]++;
            if (!p) hitZ = bz;
        }
        trail = { (uint16_t)(px + (ca >> 4) * (hitZ >> 4) / 64), (uint16_t)(py + (sa >> 4) * (hitZ >> 4) / 64), 8 };
        bool any = false;
        const Gun c = g;
        for (int i = 0; i < MOBS; i++) if (got[i]) { any = true; strike(mob[i], power(c.dmg) * got[i] * fx::rndRange(230, 283) / 256, c); }
        if (!any) burst(trail.x - (ca >> 6), trail.y - (sa >> 6), 2000, 5, HOT[g.el], 90);
    }
    if (!g.left) reload = RELOAD[g.fam] + 16;
}
static void ouch(int d) {
    if (screen != PLAY) return;
    shieldWait = 200; hurtT = 12; jolt(4); audio::sfx(FX_HURT);
    int s = shield / 10;
    if (s >= d) { shield -= (int16_t)(d * 10); return; }
    shield = 0; hp -= (int16_t)(d - s);
    if (hp > 0) return;
    hp = 0; screen = mateUp() ? DOWN : DEAD; deadT = 0; revive = 0; shake = 10; audio::sfx(FX_DEAD);
    if (wave > best) best = wave;
}

// ---------------------------------------------------------------------------
// The game

static void appear(Mob &m, uint8_t kind, int x, int y) {
    static const uint16_t HP[5] = { 38, 28, 260, 24, 520 };
    int f = HP[kind] * (100 + 28 * (wave - 1)) / (linked ? 66 : 100);       // half as tough again for two
    m = {};
    m.kind = kind; m.hp = m.full = (int16_t)(f > 32000 ? 32000 : f);
    m.x = (uint16_t)x; m.y = (uint16_t)y; m.cool = 60; m.on = true;
}
static void spawn(uint8_t kind) {
    for (Mob &m : mob) if (!m.on) {
        int x = 13, y = 13;
        for (int tries = 0; tries < 40; tries++) {          // somewhere open, a way off
            x = fx::rndRange(1, 15); y = fx::rndRange(1, 15);
            if (!mapAt(x, y) && far(x * 4096 + 2048 - px, y * 4096 + 2048 - py) > (tries < 25 ? 24000 : 14000)
                && (!linked || far(x * 4096 + 2048 - mate.x, y * 4096 + 2048 - mate.y) > 12000)) break;
        }
        if (mapAt(x, y)) { x = 1; y = 14; }
        gens ^= (uint8_t)(1 << (&m - mob));
        appear(m, kind, x * 4096 + 2048, y * 4096 + 2048);
        return;
    }
}
static void spawnAny() {
    int k = fx::rndRange(0, 10);
    spawn(k > 7 && wave > 3 ? INTERN : k > 4 && wave > 1 ? EYE : GNASH);
}
static void announce() {
    static const char *const LINE[10] = { "TESTERS, PLEASE HOLD STILL.", "THE WAIVER WAS NOT OPTIONAL.", "PLEASE RATE YOUR INJURIES.",
        "WE HIRED SOME INTERNS.", "THAT NOISE IS A FEATURE.", "LEGAL SAYS HELLO.", "SMOKE MEANS IT IS WORKING.",
        "OVERTIME IS UNPAID.", "YOUR DESK HAS BEEN SOLD.", "HR HAS LEFT THE BUILDING." };
    if (wave % 6 == 0) { say("THE REGIONAL MANAGER IS HERE.", 13, 200); }
    else if (wave % 3 == 0) { say("BIG ONE. AIM FOR THE BIG PART.", 13, 170); }
    else say(LINE[(wave < 6 ? wave - 1 - wave / 3 : fx::rndRange(0, 10))], 8, 170);
}
static void newWave() {
    if (wave < 255) wave++;
    announce();
    reserve = (uint8_t)((wave > 14 ? 16 : wave + 2) * (linked ? 3 : 2) / 2);
    if (wave % 3 == 0) spawn(wave % 6 ? BRUTE : MANAGER);
    for (int i = 0; i < 2 + wave / 3 && i < 4; i++) { spawnAny(); reserve--; }
}
static void goTo(uint8_t s) {                               // a new site: fresh ground, no leftovers
    site = s;
    setMap(s);
    for (int i = 0; i < 8; i++) colours[i] = SITE_C[s][i];
    pal::init(colours); pal::setCycling(false);
    px = 5 * 4096 + 2048; py = 5 * 4096 + (guest ? 3100 : linked ? 1000 : 2048); pa = 0; lastA = 0; nearL = -1;
    for (Mob &m : mob) m.on = false;
    for (Loot &l : loot) l.on = false;
    for (Ball &b : ball) b.t = 0;
    for (Bit &b : bits) b.t = 0;
    for (Boom &b : boom) b.t = 0;
    for (Pop &p : pops) p.t = 0;
    spit.t = arc.t = trail.t = 0; mug.on = false; reserve = 0; gap = 200; leaving = picked = false;
    mate.x = (uint16_t)px; mate.y = (uint16_t)(py + (guest ? -2100 : 2100)); mate.tx = (uint8_t)(mate.x >> 8); mate.ty = (uint8_t)(mate.y >> 8); mate.flags = 0;
}
static void offerPerks() {
    screen = BENEFITS; deadT = 0; pickd = 0; mate.flags = 0;
    for (int i = 0; i < 3; i++) {
        bool again;
        do { offer[i] = (uint8_t)fx::rndRange(0, 6); again = perk[offer[i]] > 2; for (int j = 0; j < i; j++) again |= offer[j] == offer[i]; if (perk[0] + perk[1] + perk[2] + perk[3] + perk[4] + perk[5] > 9) again = i && (offer[i] == offer[0] || (i > 1 && offer[i] == offer[1])); } while (again);
    }
    audio::sfx(FX_LEVEL);
}
static void nextSite(uint8_t s) { goTo(s); screen = PLAY; say(SITE_N[site], 12, 180); audio::sfx(FX_TAKE); }
static void start() {
    screen = PLAY; run++;
    memset(perk, 0, sizeof perk);
    goTo(0);
    hp = 100; shield = 500; shieldWait = 0; xp = kills = 0; level = 1; wave = 0; cur = 0;
    flash = 0; coolT = 0; hurtT = 0; shake = 0;
    do rollGun(guns[0], findSeed(0), 1); while (guns[0].fam != PISTOL || guns[0].rarity > 1);
    do rollGun(guns[1], findSeed(0), 1); while (guns[1].fam == PISTOL || guns[1].fam == LAUNCHER || guns[1].rarity > 1);
    reload = 0; swapT = 0; showT = 68; cyc = 999; kick = 0;
    drop(8 * 4096 + 1000, 5 * 4096 + 2600, findSeed(2), 1);
    say("WELCOME TO PRODUCT TESTING.", 12, 190);
}
static const uint8_t HURT[5] = { 10, 9, 26, 0, 17 };
static void spitAt(int i, int x, int y) { spit = { mob[i].x, mob[i].y, (uint16_t)x, (uint16_t)y, 40, HURT[mob[i].kind] }; }
static void moveMob(Mob &m, int i) {
    if (m.hurt) m.hurt--;
    if (m.elT && !--m.elT) m.el = 0;
    if (m.el == FIRE && m.elT % 30 == 0 && !guest) { hit(m, 3 + level * 2, 0, NONE, 13); if (!m.on) return; }
    if (m.el == FIRE && t60 % 6 == 0) burst(m.x, m.y, 1800, 1, HOT[FIRE], 40);
    int32_t gx = px, gy = py;                               // whom it's after
    bool him = !guest && mateUp() && (screen == DOWN || far(mate.x - m.x, mate.y - m.y) < far(px - m.x, py - m.y));
    if (him) { gx = mate.x; gy = mate.y; }
    if ((t60 + i) % 10 == 0) m.sees = ::sees(m.x, m.y, gx, gy);
    if (guest) {                                            // the host moves it (cool, round: where to)
        m.x = (uint16_t)(m.x + (m.cool * 256 + 128 - m.x) / 8); m.y = (uint16_t)(m.y + (m.round * 256 + 128 - m.y) / 8);
        return;
    }
    if (m.cool) m.cool--;
    if (m.kind == MANAGER && (t60 + i) % 420 == 0) { spawn(INTERN); say("MEET YOUR NEW COLLEAGUE.", 12); }
    int ex = gx - m.x, ey = gy - m.y, d = far(ex, ey);
    static const uint8_t SPEED[5] = { 60, 44, 33, 92, 30 };
    int sp = SPEED[m.kind] + (wave > 20 ? 20 : wave), reach = m.kind == EYE ? 16000 : m.kind == MANAGER ? 20000 : 4300;
    if (m.el == ICE) sp /= 3;
    if (m.el == SHOCK && (t60 & 16)) sp = 0;
    if (d > reach || !m.sees) {
        if (!m.sees || m.round) {                           // round the walls, a tile at a time
            int tx = m.x >> 12, ty = m.y >> 12, k = wayFrom(tx, ty);
            tx += k == 0 ? 1 : k == 1 ? -1 : 0; ty += k == 2 ? 1 : k == 3 ? -1 : 0;
            ex = tx * 4096 + 2048 - m.x; ey = ty * 4096 + 2048 - m.y; d = far(ex, ey);
        }
        int mx = ex * sp / (d + 1), my = ey * sp / (d + 1), wasX = m.x, wasY = m.y;
        if (m.kind == EYE || open(m.x + mx, m.y)) if (!mapAt((m.x + mx * 8) >> 12, m.y >> 12)) m.x = (uint16_t)(m.x + mx);
        if (m.kind == EYE || open(m.x, m.y + my)) if (!mapAt(m.x >> 12, (m.y + my * 8) >> 12)) m.y = (uint16_t)(m.y + my);
        if (m.round) m.round--;
        else if (far(m.x - wasX, m.y - wasY) < sp / 2) m.round = 90;     // caught on a corner: go round it
    }
    if (m.sees && !m.cool && far(gx - m.x, gy - m.y) < reach + 500) {
        if (m.kind == INTERN) { kill(m, NONE, 0); return; }
        if (m.kind == EYE || m.kind == MANAGER) { if (!spit.t) { spitAt(i, gx, gy); spitN++; spitOf = (uint8_t)i; m.cool = m.kind == EYE ? 150 : 70; } }
        else { m.cool = 76; if (him) hurtMate = (uint8_t)(hurtMate + HURT[m.kind]); else ouch(HURT[m.kind]); }
    }
    for (int j = 0; j < MOBS; j++) if (j != i && mob[j].on) {  // elbow room
        int x = m.x - mob[j].x, y = m.y - mob[j].y;
        if (far(x, y) < 2400) { int k = x > 0 ? 24 : -24, l = y > 0 ? 24 : -24; if (open(m.x + k, m.y)) m.x = (uint16_t)(m.x + k); if (open(m.x, m.y + l)) m.y = (uint16_t)(m.y + l); }
    }
}
static void look() {                                        // the loot in front of you
    int b = -1, bd = 7000;
    for (int i = 0; i < 5; i++) if (loot[i].on) {
        int d = far(loot[i].x - px, loot[i].y - py), sx, z;
        if (d < bd && (d < 2600 || (project(loot[i].x, loot[i].y, sx, z) && sx > 14 && sx < 114))) { b = i; bd = d; }
    }
    if (b >= 0 && (b != nearL || nearG.seed != loot[b].seed)) rollGun(nearG, loot[b].seed, loot[b].lv);
    nearL = (int8_t)b;
}
static void steps(uint8_t held, uint8_t hits) {             // 1/60 s of play
    bool strafe = (held & B_BUTTON) && (held & (LEFT_BUTTON | RIGHT_BUTTON));
    if (!strafe) { if (held & LEFT_BUTTON) pa -= 290; if (held & RIGHT_BUTTON) pa += 290; }
    int quick = 100 + 12 * perk[SHOES], v = (held & UP_BUTTON ? 145 : held & DOWN_BUTTON ? -105 : 0) * quick / 100;
    int s = strafe ? (held & RIGHT_BUTTON ? 115 : -115) * quick / 100 : 0;
    int ca = cos14(pa), sa = sin14(pa), dx = (ca * v - sa * s) >> 14, dy = (sa * v + ca * s) >> 14;
    if (open(px + dx, py)) px += dx;
    if (open(px, py + dy)) py += dy;
    walking = v || s;
    if (shieldWait) shieldWait--; else if (shield < fullShield()) shield += 2;
    for (int k = (int)(t60 % 3) < perk[COFFEE] ? 2 : 1; k && reload; k--) if (!--reload) guns[cur].left = guns[cur].mag;
    if (mug.on && hp < fullHp() && far(mug.x - px, mug.y - py) < 3000) { mug.on = false; heal(30); say("COFFEE. +30 HEALTH.", 9); audio::sfx(FX_TAKE); }
    if (hits & SELECT_BUTTON) { cur ^= 1; swapT = 28; reload = 0; showT = 0; flash = 0; cyc = 999; audio::sfx(FX_CLICK); for (Ball &b : ball) b.t = 0; }
    look();
    if ((hits & B_BUTTON) && nearL >= 0) {
        Loot &l = loot[nearL];
        uint32_t os = guns[cur].seed; uint8_t ol = guns[cur].lv, orr = guns[cur].rarity;
        guns[cur] = nearG; guns[cur].left = nearG.mag;
        l.seed = os; l.lv = ol; l.rarity = orr;
        reload = 0; showT = 68; flash = 0; cyc = 999; kick = 0; coolT = 0;
        for (Ball &b : ball) b.t = 0;
        audio::sfx(FX_TAKE);
    }
    if (held & A_BUTTON) fire();
}
static void backUp() { hp = (int16_t)(fullHp() / 2); screen = PLAY; say("BACK TO WORK.", 9); audio::sfx(FX_TAKE); }
static void cleared() { if (screen == DOWN) backUp(); heal(25); }
static void step(uint8_t held, uint8_t hits) {
    t60++;
    if (screen == PLAY) steps(held, hits);
    else if (deadT < 1000) deadT++;                         // (it once ran past what it could hold: no restart)
    sway += (((int16_t)(pa - lastA) * 19 / 4) - sway) >> 3; lastA = pa;
    kick = kick * 3662 >> 12;
    if (cyc < 999) cyc++;
    if (flash) flash--;
    if (showT) showT--;
    if (swapT) swapT--;
    if (coolT > 0) coolT--;
    if (hurtT) hurtT--;
    if (msgT) msgT--;
    if (shake && (t60 & 1)) shake--;
    if (trail.t) trail.t--;
    if (arc.t) arc.t--;
    int alive = 0;
    for (int i = 0; i < MOBS; i++) if (mob[i].on) { moveMob(mob[i], i); alive += mob[i].on; }
    if (linked) {
        mate.x = (uint16_t)(mate.x + (mate.tx * 256 + 128 - mate.x) / 8); mate.y = (uint16_t)(mate.y + (mate.ty * 256 + 128 - mate.y) / 8);
        if (screen == DOWN) {                               // a coworker beside you gets you up; half as fast while shooting
            if (!mateUp()) screen = DEAD;
            else if (!beside()) { if (revive && (t60 & 1)) revive--; }
            else if ((!(mate.flags & F_BUSY) || (t60 & 1)) && ++revive >= UP) backUp();
        } else if (screen == DEAD && mateUp()) screen = DOWN;
    } else if (screen == DOWN) screen = DEAD;
    if ((screen == PLAY || screen == DOWN) && !guest) {
        if (reserve && (alive < 2 || (alive < MOBS - 1 && t60 % 150 == 0))) { spawnAny(); reserve--; }
        else if (!alive && !reserve) {                      // a wave cleared
            if (!gap) { cleared(); leaving = wave % 3 == 0; gap = leaving ? 560 : 200; }
            else if (!--gap) { if (leaving) offerPerks(); else newWave(); }
        }
    }
    if (spit.t && !--spit.t && far(px - spit.tx, py - spit.ty) < 2700) ouch(spit.hurt);
    for (Ball &b : ball) if (b.t) {
        int cx = cos14(b.a) >> 6, cy = sin14(b.a) >> 6;
        b.t--;
        for (int k = 0; k < 3 && b.t; k++) {
            b.x = (uint16_t)(b.x + cx); b.y = (uint16_t)(b.y + cy);
            bool h = mapAt(b.x >> 12, b.y >> 12) != 0;
            for (Mob &m : mob) h |= m.on && far(m.x - b.x, m.y - b.y) < 1900;
            if (h) { b.x = (uint16_t)(b.x - cx * 2); b.y = (uint16_t)(b.y - cy * 2); explode(b); }
        }
        if (t60 & 1) burst(b.x, b.y, 1700, 1, HOT[guns[cur].el], 40);
    }
    for (Bit &b : bits) if (b.t) {
        b.t--; b.x = (uint16_t)(b.x + b.vx); b.y = (uint16_t)(b.y + b.vy); b.z += b.vz; b.vz -= 6;
        if (b.z < 0) { b.z = 0; b.vz = (int16_t)(-b.vz * 2 / 5); b.vx = (int16_t)(b.vx * 3 / 4); b.vy = (int16_t)(b.vy * 3 / 4); }
    }
    for (Boom &b : boom) if (b.t) b.t--;
    for (Pop &p : pops) if (p.t) p.t--;
}

// ---------------------------------------------------------------------------
// Two players: the host says how things are seven times a second, and the guest
// answers each time, so they never talk at once. Any packet can be lost: harm
// goes as running totals, and everything else is said again in the next one.
//   both   type, pair, x, y, angle (down: how nearly up), flags, run
//   host   wave, site, gap / 4, harm to the guest, shot number and whose, its x, y, gens; each monster: x, y, what it is, health
//   guest  gens, harm to each slot (two bytes)
//   lobby  type, version, my number, yours if I've heard it

static const uint8_t VERSION = 2;
static uint16_t ms() { return (uint16_t)millis(); }
static void unlink() {
    if (!linked) return;
    linked = guest = false; mate.flags = 0;
    if (!gap && !wave) gap = 200;
    say("YOUR COWORKER HAS LEFT.", 13, 200);
}
static void tell(uint8_t extra = 0) {
    uint8_t b[lora::MOST], n = 7;
    b[0] = guest ? 'G' : 'H'; b[1] = (uint8_t)(nonce ^ mateNonce); b[2] = (uint8_t)(px >> 8); b[3] = (uint8_t)(py >> 8); b[4] = screen == DOWN ? revive : (uint8_t)(pa >> 8);
    b[5] = (uint8_t)(extra | (flash ? F_FIRE : 0) | (coolT > 0 ? F_BUSY : 0) | (screen == DOWN || screen == DEAD ? F_DOWN : 0) | (picked ? F_PICKED : 0) | (screen == PAUSE ? F_PAUSE : 0)
                     | (screen == BENEFITS ? F_BENEFITS : 0) | (leaving ? F_LEAVING : 0));
    b[6] = run;
    if (guest) {
        b[n++] = gens;
        for (uint16_t d : dealt) { b[n++] = (uint8_t)d; b[n++] = (uint8_t)(d >> 8); }
    } else {
        b[n++] = wave; b[n++] = site; b[n++] = (uint8_t)((gap + 3) / 4); b[n++] = hurtMate;
        b[n++] = (uint8_t)(spitN << 3 | spitOf); b[n++] = (uint8_t)(spit.tx >> 8); b[n++] = (uint8_t)(spit.ty >> 8); b[n++] = gens;
        for (const Mob &m : mob) {
            b[n++] = (uint8_t)(m.x >> 8); b[n++] = (uint8_t)(m.y >> 8); b[n++] = (uint8_t)(m.on << 7 | m.el << 3 | m.kind);
            b[n++] = (uint8_t)((m.hp * 255 + m.full - 1) / (m.full ? m.full : 1));
        }
    }
    lora::send(b, n);
}
static void hear(const uint8_t *b) {
    if (b[1] != (uint8_t)(nonce ^ mateNonce) || b[0] != (guest ? 'H' : 'G')) return;
    heardAt = ms();
    if (b[5] & F_BYE) { unlink(); return; }
    bool fresh = guest && b[6] != run;
    if (fresh) { start(); run = b[6]; wave = 0; gens = (uint8_t)~b[14]; gone = 0; hurtMate = b[10]; spitN = b[11]; }
    if (b[6] != run) return;                                // the guest is still in the last game
    if ((b[5] & ~mate.flags) & F_DOWN) say("COWORKER DOWN! STAND BY THEM.", 13, 200);
    if ((mate.flags & ~b[5]) & F_DOWN) { say("COWORKER IS BACK UP.", 9); audio::sfx(FX_LEVEL); }
    mate.tx = b[2]; mate.ty = b[3]; mate.up = b[4]; mate.flags = b[5];
    if (b[5] & F_FIRE) addBoom(mate.x + (cos14((uint16_t)(b[4] << 8)) >> 4), mate.y + (sin14((uint16_t)(b[4] << 8)) >> 4), 8, 7, 0);
    theirs = true;
    if (!guest) for (int i = 0; i < MOBS; i++) {
        uint16_t d = (uint16_t)(b[8 + i * 2] | b[9 + i * 2] << 8), more = (uint16_t)(d - dealt[i]);
        dealt[i] = d;
        if (more && !((b[7] ^ gens) >> i & 1)) hit(mob[i], more, 0, NONE, 10);
    } else {
        if (b[8] != site) nextSite(b[8]);
        else if ((b[5] & F_BENEFITS) && screen != BENEFITS && !picked) { if (screen == DOWN) backUp(); offerPerks(); }
        if (b[7] != wave) { wave = b[7]; if (wave) announce(); }
        if (b[9] && !gap && wave) cleared();
        gap = (int16_t)(b[9] * 4); leaving = b[5] & F_LEAVING;
        for (int i = 0; i < MOBS; i++) {
            Mob &m = mob[i];
            const uint8_t *s = b + 15 + i * 4, bit = (uint8_t)(1 << i);
            bool on = s[2] & 128, other = (b[14] ^ gens) & bit;
            if (m.on && (other || !on)) kill(m, NONE, 0);
            if (other) { gens ^= bit; gone &= (uint8_t)~bit; if (on) appear(m, s[2] & 7, s[0] * 256 + 128, s[1] * 256 + 128); }
            if (!m.on) continue;
            m.cool = s[0]; m.round = s[1];
            int h = s[3] * m.full / 255 + 1;
            if (h < m.hp) { m.hp = (int16_t)h; m.hurt = 5; }
            if (s[2] >> 3 & 7) { m.el = s[2] >> 3 & 7; m.elT = 30; }
        }
        if (b[11] != spitN) { spitN = b[11]; spitAt(b[11] & 7, b[12] * 256 + 128, b[13] * 256 + 128); }
        uint8_t d = (uint8_t)(b[10] - hurtMate);
        hurtMate = b[10];
        if (d) ouch(d);
    }
    theirs = false;
    if (guest) tell();
}
static void net() {
    static uint16_t sent;
    static uint8_t wait;
    uint8_t b[lora::MOST];
    for (int n; (n = lora::recv(b));) {
        if (b[0] == 'L') {
            if (b[1] != VERSION || linked || screen != LOBBY) continue;
            mateNonce = (uint16_t)(b[2] | b[3] << 8);
            if ((b[4] | b[5] << 8) != nonce) continue;
            guest = nonce < mateNonce;                      // it hears us: the bigger number is the host
            if (!guest) { linked = true; heardAt = ms(); memset(dealt, 0, sizeof dealt); start(); }
        } else if (linked) hear(b);
        else if (screen == LOBBY && b[0] == 'H' && b[1] == (uint8_t)(nonce ^ mateNonce)) {
            linked = guest = true; memset(dealt, 0, sizeof dealt); run = (uint8_t)(b[6] - 1); hear(b);
        }
    }
    uint16_t t = ms();
    if (linked && (uint16_t)(t - heardAt) > 5000) unlink();
    if ((uint16_t)(t - sent) < wait) return;
    if (screen == LOBBY) {
        uint8_t h[6] = { 'L', VERSION, (uint8_t)nonce, (uint8_t)(nonce >> 8), (uint8_t)mateNonce, (uint8_t)(mateNonce >> 8) };
        lora::send(h, 6); wait = (uint8_t)(120 + (t * nonce >> 9 & 127)); sent = t;      // (by the chip's own number: rnd() is the same on both, and they'd talk at once for ever)
    } else if (linked && (!guest || (uint16_t)(t - heardAt) > 600)) { tell(); wait = guest ? 250 : 145; sent = t; }
}

// ---------------------------------------------------------------------------
// Drawing

static void bolt(int x0, int y0, int x1, int y1, uint8_t c, int am) {
    int x = x0, y = y0;
    for (int i = 1; i <= 6; i++) {
        int X = x0 + (x1 - x0) * i / 6, Y = y0 + (y1 - y0) * i / 6;
        if (i < 6) { X += fx::rndRange(-am, am + 1); Y += fx::rndRange(-am, am + 1); }
        gfx_line(x, y + 1, X, Y + 1, c); gfx_line(x, y, X, Y, 8);
        x = X; y = Y;
    }
}
static int bump(int c, int a, int b) { return c < a || c > b ? 0 : sin14((uint16_t)((c - a) * 32768 / (b - a))); }     // 0..16384
static uint16_t ease(int u) { return (uint16_t)((int64_t)u * u * (3 * 4096 - 2 * u) >> 24); }                       // 0..4096

// How the gun is held, in 1/16 units and 65536ths of a turn.
static void holdGun(Pose &p) {
    const Gun &g = guns[cur];
    static const uint16_t KICK[6] = { 141, 56, 90, 230, 256, 256 };
    int F = g.fam, R = KICK[F], bob = walking ? 1 : 0;
    memset(&p, 0, sizeof p);
    int k = kick, ya = (F == SNIPER ? -2086 : -520) - sway * 3, pi = k * R / 256 * 5736 >> 12, ro = -sway * 4;
    p.x = (F == LAUNCHER ? 144 : F == SNIPER ? 176 : 106) + (cos14((uint16_t)(t60 * 780)) * 13 >> 15) * bob + (sway >> 5);
    p.y = (F == LAUNCHER ? -150 : -122) - abs(sin14((uint16_t)(t60 * 780))) * 13 * bob / 16384 + (sin14((uint16_t)(t60 * 260)) >> 12);
    p.z = (F == LAUNCHER ? 336 : 240) - (k * R / 256 * 96 >> 12);
    if (F == PISTOL) p.tag[SLIDE].z = (int16_t)(-64 * k >> 12);
    if (F == SMG) { p.tag[SLIDE].z = (int16_t)(-48 * k >> 12); ro += fx::rndRange(-600, 601) * k >> 12; }
    if (F == SHOTGUN) { int q = bump(cyc, 10, 34); p.tag[PUMP].z = (int16_t)(-96 * q >> 14); pi += 2300 * q >> 14; ro -= 3650 * q >> 14; }
    if (F == SNIPER) { int q = bump(cyc, 14, 48); p.tag[BOLT] = { (int16_t)(19 * q >> 14), (int16_t)(24 * q >> 14), (int16_t)(-96 * q >> 14), 0 }; ro += 5200 * q >> 14; ya += 1250 * q >> 14; }
    if (F == LAUNCHER) p.tag[DRUM].rot = (uint16_t)(cyc < 28 ? ease(cyc * 4096 / 28) * 10923 >> 12 : 0);
    if (reload && reload <= RELOAD[F]) {
        int u = 4096 - reload * 4096 / RELOAD[F], e = sin14((uint16_t)(u * 8));
        int dr = (u < 2048 ? -(u > 490 ? u - 490 : 0) : -(u < 3600 ? 3600 - u : 0)) * 832 >> 12;
        auto E = [e](int v) { return v * e >> 14; };
        if (F == PISTOL) { pi += ease(u) * 16; p.y += E(32); p.z += E(64); }
        if (F == SMG) { ro -= E(11470); ya -= E(5215); p.y += E(48); p.z += E(48); }
        if (F == RIFLE) { ya -= E(9900); ro += E(3650); p.x += E(48); p.y += E(32); p.z += E(80); }
        if (F == SHOTGUN) { pi += E(5736); ro -= E(6258); p.y += E(32); p.z += E(48); p.tag[PUMP].z = (int16_t)(-abs(sin14((uint16_t)(u * 32)) * 96 >> 14)); }
        if (F == SNIPER) { ya -= E(8344); ro += E(4172); p.x += E(64); p.y += E(16); p.z += E(128); int q = abs(sin14((uint16_t)(u * 16)));
                           p.tag[BOLT] = { (int16_t)(19 * q >> 14), (int16_t)(24 * q >> 14), (int16_t)(-96 * q >> 14), 0 }; }
        if (F == SMG || F == RIFLE || F == SNIPER) p.tag[MAG].y = (int16_t)dr;
        if (F == LAUNCHER) { ya -= E(10950); pi += E(2608); p.x += E(64); p.y += E(48); p.z += E(160); p.tag[DRUM] = { (int16_t)-E(80), (int16_t)-E(48), 0, (uint16_t)(u * 48) }; }
    }
    if (swapT) { int q = swapT * 4096 / 28; p.y -= (q * q >> 12) * 256 >> 12; pi -= 9400 * q >> 12; ya += 6260 * q >> 12; }
    if (showT) {
        int u = 4096 - showT * 4096 / 68, e = sin14((uint16_t)(u * 8));
        ya += ease(u) * 16; p.x -= 80 * e >> 14; p.y += 64 * e >> 14; p.z += (F == LAUNCHER ? 400 : F == SNIPER ? 760 : 330) * e >> 14;
    }
    if (screen == DEAD || screen == DOWN) { int q = deadT > 40 ? 40 : deadT; p.y -= q * 7; ro += q * 250; }
    p.yaw = (uint16_t)ya; p.pitch = (uint16_t)pi; p.roll = (uint16_t)ro;
    p.lit = flash > 5 ? 1 : 0;
}
// A gun on show, side on, its middle at (x, y).
static void showGun(const Gun &g, int x, int y, uint16_t yaw, int size) {
    static const uint16_t FAR[6] = { 768, 995, 1318, 1318, 1720, 1200 };
    static const uint16_t MIDDLE[6] = { 64, 72, 110, 110, 330, 128 };
    Pose p;
    memset(&p, 0, sizeof p);
    int len = gunLong(g), z = FAR[g.fam] * (len > 16 ? len : 16) * 16 / size, mid = MIDDLE[g.fam] * len / 16;
    p.whole = true; p.yaw = yaw; p.pitch = 1250;
    p.x = (x * 2 - 127) * z / 168 - (sin14(yaw) * mid >> 14);
    p.y = (HZ - y) * z / 84 + (g.fam == PISTOL ? 24 : 0);
    p.z = z - (cos14(yaw) * mid >> 14);
    gunPrepare(g, p);
    gunDraw();
}

static bool spot(int32_t x, int32_t y, int h, int &X, int &Y, int &z) {       // h: height off the floor, 1/4096 tiles
    if (!project(x, y, X, z)) return false;
    Y = HZ + (1802 - h) * 88 / z;
    return (unsigned)X < 128 && colD[X] > z - 1500;
}
static void drawMobs() {
    int sx[MOBS + 1], z[MOBS + 1];
    uint8_t o[MOBS + 1], n = 0;
    for (uint8_t i = 0; i <= MOBS; i++) if (i == MOBS ? linked && project(mate.x, mate.y, sx[i], z[i]) : mob[i].on && project(mob[i].x, mob[i].y, sx[i], z[i])) {
        int j = n++;
        for (; j && z[o[j - 1]] < z[i]; j--) o[j] = o[j - 1];
        o[j] = i;
    }
    for (int k = 0; k < n; k++) {
        if (o[k] == MOBS) {                                 // your coworker, flashing when down
            int x = sx[MOBS], y = HZ - 130000 / z[MOBS] - 4;
            drawMob(COWORKER, x, z[MOBS], 0, (mate.flags & F_DOWN) && (t60 & 16), t60 * ((mate.x >> 8) != mate.tx || (mate.y >> 8) != mate.ty));
            if ((unsigned)x < 126 && x > 1 && y > 1 && colD[x] > z[MOBS]) { gfx_hline(x - 2, y, 5, 10); gfx_hline(x - 1, y + 1, 3, 10); gfx_pixel(x, y + 2, 10); }
            continue;
        }
        const Mob &m = mob[o[k]];
        int x = sx[o[k]], d = z[o[k]], y = HZ - 170000 / d;
        drawMob(m.kind, x, d, m.el, m.hurt, t60 + o[k] * 13);
        if ((unsigned)x < 128 && colD[x] > d && m.hp < m.full && y > 1) { gfx_fillRect(x - 9, y, 18, 3, 0); gfx_fillRect(x - 8, y + 1, 1 + 15 * m.hp / m.full, 1, 13); }
    }
}
static void drawLoot() {                                    // a beam of light and a little gun, by rarity
    for (int i = 0; i < 5; i++) {
        const Loot &l = loot[i];
        int X, Y, z;
        if (!l.on || !project(l.x, l.y, X, z) || (unsigned)X > 127 || colD[X] < z) continue;
        int h = 360448 / z, floorY = HZ + (h * 113 >> 8), w = 1 + h / 24, top = floorY - h * (90 + l.rarity * 34) / 256;
        uint8_t c = RARITY_C[l.rarity];
        if (floorY > VH) floorY = VH;
        if (top < 0) top = 0;
        for (int x = X - w; x <= X + w; x++) if ((unsigned)x < 128) for (int y = top + ((x + top + (t60 >> 2)) & 1); y < floorY; y += 2) gfx_pixel(x, y, c);
        int s = h / 6 < 3 ? 3 : h / 6, b = HZ + (h * 90 >> 8) + (sin14((uint16_t)(t60 * 500 + i * 9000)) * h >> 19), k = s / 4 + 1;
        if (b > VH - 2 * k - 1) b = VH - 2 * k - 1;
        gfx_fillRect(X - s - 1, b - 1, s * 2 + 2, k + 2, 0); gfx_fillRect(X - s / 2 - 1, b, k + 2, k * 2 + 1, 0);
        gfx_fillRect(X - s, b, s * 2, k, c); gfx_fillRect(X - s / 2, b + k, k, k, 14);
    }
}
static char *num(char *b, unsigned v) {
    char d[6]; int n = 0;
    do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 6);
    while (n) *b++ = d[--n];
    *b = 0;
    return b;
}
static void drawFx() {
    int X, Y, z;
    if (mug.on && project(mug.x, mug.y, X, z) && (unsigned)X < 128 && colD[X] > z) {        // a mug, steaming
        int h = 360448 / z, s = h / 9 < 2 ? 2 : h / 9, y = HZ + (h * 113 >> 8) - s * 2;
        if (y < VH) {
            int t = VH - y < s * 2 ? VH - y : s * 2;
            gfx_fillRect(X - s - 1, y - 1, s * 2 + s / 2 + 3, t + 1, 0); gfx_fillRect(X + s, y + s / 3, s / 2 + 1, s, 8); gfx_fillRect(X - s, y, s * 2, t, 8); gfx_fillRect(X - s, y, s * 2, s / 3 + 1, 3);
            if (t > s) gfx_fillRect(X - s / 2, y + s * 2 / 3 + 1, s, s * 2 / 3, 9);
            for (int i = 1; i < s; i++) gfx_pixel(X + (sin14((uint16_t)(t60 * 900 + i * 6000)) * s >> 16), y - 2 - i, 8);
        }
    }
    for (Boom &b : boom) if (b.t && spot(b.x, b.y, 1720, X, Y, z)) {
        int u = 256 - b.t * 256 / b.T, r = b.r * 18000 / z * (90 + fx::ease(fx::OUT_CUBIC, u, 256) * 166 / 256) / 256;
        star(X, Y, r > 70 ? 70 : r, b.el, (uint16_t)(b.x * 37 + (b.t >> 2) * 9973), b.t > 10 ? (flash ? 3 : 4) : 2);
    }
    for (Bit &b : bits) if (b.t && spot(b.x, b.y, b.z, X, Y, z)) {
        int w = 9000 / z;
        w = w < 1 ? 1 : w > 5 ? 5 : w;
        if (Y >= 0 && Y < VH - w) gfx_fillRect(X, Y, w, w, b.c);
    }
    for (Ball &b : ball) if (b.t && spot(b.x, b.y, 1720, X, Y, z)) { int r = 65000 / z; star(X, Y, r > 26 ? 26 : r + 2, guns[cur].el, (uint16_t)(t60 * 7919), 3); }
    if (spit.t) {
        int u = 40 - spit.t, x = spit.x + (spit.tx - spit.x) * u / 40, y = spit.y + (spit.ty - spit.y) * u / 40;
        if (spot(x, y, 1900, X, Y, z)) { int r = 40000 / z; r = r > 20 ? 20 : r + 1; gfx_fillCircle(X, Y, r + 1, 0); gfx_fillCircle(X, Y, r, 11); gfx_fillCircle(X - r / 3, Y - r / 3, r / 3, 8); }
    }
    int ax, ay;
    if (arc.t && project(trail.x, trail.y, X, z) && project(arc.x, arc.y, ax, ay)) bolt(X, HZ, ax, HZ, 2, 5);
    for (Pop &p : pops) if (p.t && project(p.x, p.y, X, z)) {
        char b[8];
        num(b, p.n);
        int w = text35Width(b), y = HZ - 80000 / z - (48 - p.t) / 2;
        if (y < 10) y = 10;
        text35(X - w / 2 + 1, y + 1, b, 0); text35(X - w / 2, y, b, p.c);
    }
}
static void drawBlast() {
    const Gun &g = guns[cur];
    int tx, ty, X, Y, z;
    gunTip(tx, ty);
    if (trail.t && g.fam != LAUNCHER && project(trail.x, trail.y, X, z)) {
        Y = HZ + 8192 / z;
        if (g.el == SHOCK) bolt(tx, ty, X, Y, 2, 6);
        else {
            uint8_t c = HOT[g.el][trail.t > 4 ? 0 : 1];
            gfx_line(tx, ty, X, Y, c); gfx_line(tx + 1, ty, X, Y, c);
            if (g.fam == SNIPER) { gfx_line(tx, ty + 1, X, Y, HOT[g.el][1]); gfx_line(tx - 1, ty, X, Y, HOT[g.el][2]); }
        }
    }
    if (!flash) return;
    static const uint8_t R[6] = { 27, 24, 28, 38, 34, 58 }, S[11] = { 0, 90, 154, 190, 218, 236, 246, 255, 255, 243, 210 };
    int r = R[g.fam] * S[flash] >> 8;
    if (g.rarity == 4) r = r * 6 / 5;
    star(tx, ty, r, g.el, (uint16_t)(blastSeed + (flash >> 1) * 7000), flash > 4 ? 4 : 2, g.fam == SNIPER ? 435 : g.fam == SHOTGUN ? 320 : 256);
    if (g.el == SHOCK) for (int i = 0; i < 3; i++) { uint16_t a = (uint16_t)fx::rnd(); bolt(tx, ty, tx + (cos14(a) * r * 3 >> 15), ty + (sin14(a) * r * 5 >> 16), 2, 4); }
}

static void middle(int y, const char *s, uint8_t c) { int x = 64 - text35Width(s) / 2; text35(x + 1, y + 1, s, 0); text35(x, y, s, c); }
static void stat(int x, int y, const char *n, int v, int mine, int tenths) {
    char b[10], *e;
    text35(x, y, n, 14);
    if (tenths) { e = num(b, (unsigned)v / 10); *e++ = '.'; e = num(e, (unsigned)v % 10); } else num(b, (unsigned)v);
    int w = text35(x + 22, y, b, 8);
    if (mine >= 0 && v != mine) {                           // better or worse than yours
        int X = x + 24 + w, up = v > mine;
        for (int i = 0; i < 3; i++) gfx_hline(X + (up ? 2 - i : i), y + 1 + i, 1 + (up ? i : 2 - i) * 2, up ? 9 : 13);
    }
}
static void card(int x, int y, const Gun &g, const Gun *mine) {
    uint8_t c = RARITY_C[g.rarity];
    char b[24];
    gfx_fillRect(x, y, 118, 56, 0); gfx_rect(x, y, 118, 56, c); gfx_fillRect(x + 1, y + 1, 116, 9, c);
    gunName(g, b); text35(x + 4, y + 3, b, 0);
    num(b, g.lv); text35(x + 114 - text35Width(b), y + 3, b, 0);
    stat(x + 60, y + 13, "DMG", g.dmg, mine && mine->pellets == g.pellets ? mine->dmg : -1, 0);
    if (g.pellets > 1) { num(b + 1, g.pellets); b[0] = 'X'; text35(x + 114 - text35Width(b), y + 13, b, 8); }
    stat(x + 60, y + 20, "RATE", g.rate, mine ? mine->rate : -1, 1);
    stat(x + 60, y + 27, "MAG", g.mag, mine ? mine->mag : -1, 0);
    stat(x + 60, y + 34, "DPS", gunDps(g), mine ? gunDps(*mine) : -1, 0);
    int w = text35(x + 4, y + 41, RARITY[g.rarity], c); text35(x + 8 + w, y + 41, FAMILY[g.fam], c);
    if (g.quirk) text35(x + 4, y + 48, QUIRK[g.quirk], 13);
    else if (g.el) { w = text35(x + 4, y + 48, ELEMENT[g.el], ELEMENT_C[g.el]); text35(x + 8 + w, y + 48, "DAMAGE", ELEMENT_C[g.el]); }
}
static uint16_t slowest, shownSlow, meanMs;                 // 1/10 ms
static void bar(int x, int y, int w, int v, int of, uint8_t c) { gfx_fillRect(x, y, w, 5, 15); if (v > 0) gfx_fillRect(x, y, (w * v + of - 1) / of, 5, c); }
static void hud() {
    char b[16], *e;
    const Gun &g = guns[cur];
    gfx_fillRect(0, VH, 128, 22, 0); gfx_hline(0, VH, 128, 15);
    text35(2, VH + 3, "HP", 14); bar(12, VH + 3, 36, hp, fullHp(), hp < 30 ? 13 : 9);
    text35(2, VH + 10, "SH", 14); bar(12, VH + 10, 36, shield, fullShield(), 10);
    text35(num(b, level) ? 53 : 0, VH + 3, "LV", 12); text35(62, VH + 3, b, 12); bar(53, VH + 10, 18, xp, level * 60, 12);
    if (reload) { e = b; memcpy(b, "RELOAD", 7); } else { e = num(b, g.left); *e++ = '/'; num(e, g.mag); }
    text35(126 - text35Width(b), VH + 3, b, reload ? 13 : 8);
    text35(126 - text35Width(FAMILY[g.fam]), VH + 10, FAMILY[g.fam], RARITY_C[g.rarity]);
    if (numbers) {
        int w = text35(2, VH + 17, "FPS ", 14); num(b, meanMs ? 10000 / meanMs : 0); text35(2 + w, VH + 17, b, 8);
        w = text35(40, VH + 17, "WORST ", 14); e = num(b, shownSlow / 10); *e++ = '.'; num(e, shownSlow % 10); text35(40 + w, VH + 17, b, shownSlow > 334 ? 13 : 9);
    } else {
        int w = text35(2, VH + 17, "WAVE ", 14); num(b, wave); text35(2 + w, VH + 17, b, 8);
        num(b, kills); w = text35Width(b); text35(126 - w, VH + 17, b, 8); text35(126 - w - 24, VH + 17, "KILLS", 14);
    }
    // Radar: the 16 tiles of the site, a little over a pixel each.
    gfx_fillRect(107, 1, 20, 20, 0);
    for (int y = 0; y < 18; y++) for (int x = 0; x < 18; x++) if (mapAt(x * 57 >> 6, y * 57 >> 6)) gfx_pixel(108 + x, 2 + y, 15);
    auto dot = [](int x, int y, uint8_t c) { gfx_pixel(108 + (x * 18 >> 16), 2 + (y * 18 >> 16), c); };
    for (const Loot &l : loot) if (l.on) dot(l.x, l.y, RARITY_C[l.rarity]);
    if (mug.on) dot(mug.x, mug.y, 9);
    for (const Mob &m : mob) if (m.on) dot(m.x, m.y, 13);
    if (linked && !((mate.flags & F_DOWN) && (t60 & 8))) dot(mate.x, mate.y, 10);
    if (t60 & 16) dot(px, py, 8);
}

static void drawPlay() {
    bool busy = false;
    drawLoot();
    drawMobs();
    drawFx();
    drawBlast();
    gunDraw();
    for (const Mob &m : mob) busy |= m.on && m.sees && far(m.x - px, m.y - py) < 7 * 4096;
    if (!reload && !showT && screen == PLAY) { gfx_pixel(63, HZ - 4, 8); gfx_pixel(63, HZ + 2, 8); gfx_pixel(60, HZ - 1, 8); gfx_pixel(66, HZ - 1, 8); }
    if (hurtT) { gfx_rect(0, 0, 128, VH, 13); gfx_rect(1, 1, 126, VH - 2, 13); }
    hud();
    if (screen == DEAD) {
        char b[20], *e;
        gfx_fillRect(10, 26, 108, 60, 0); gfx_rect(10, 26, 108, 60, 13);
        middle(31, "EMPLOYEE TERMINATED", 13);
        memcpy(b, "WAVE ", 5); e = num(b + 5, wave); memcpy(e, "  BEST ", 7); num(e + 7, best); middle(43, b, 8);
        e = num(b, kills); memcpy(e, " KILLS", 7); middle(52, b, 8);
        static const char *const TITLE_N[6] = { "UNPAID INTERN", "TEMP", "TESTER", "SENIOR TESTER", "KNOWN LIABILITY", "SHAREHOLDER" };
        middle(62, TITLE_N[wave / 3 > 5 ? 5 : wave / 3], 14);
        if (guest) middle(75, "WAITING FOR THE BOSS", 14); else if (deadT > 60 && (t60 & 32)) middle(75, "A REAPPLY", 12);
        return;
    }
    if (screen == BENEFITS) {
        gfx_fillRect(6, 12, 116, 84, 0); gfx_rect(6, 12, 116, 84, 12);
        middle(17, "PICK A BENEFIT", 12);
        for (int i = 0; i < 3; i++) {
            int y = 27 + i * 20, on = i == pickd;
            if (on) gfx_fillRect(10, y, 108, 18, 1);
            text35(20, y + 3, PERK_N[offer[i]], on ? 12 : 8); text35(20, y + 10, PERK_D[offer[i]], on ? 8 : 14);
            if (on) text35(13, y + 6, ">", 12);
        }
        middle(88, picked ? "WAITING FOR COWORKER" : "A ACCEPT", (t60 & 32) ? 8 : 14);
        return;
    }
    if (screen == PAUSE) {
        gfx_fillRect(20, 34, 88, 40, 0); gfx_rect(20, 34, 88, 40, 8);
        middle(39, "UNPAID BREAK", 12); middle(50, "START RESUME", 8); middle(58, "SELECT FPS", 14); middle(66, "B QUIT", 14);
        return;
    }
    bool me = screen == DOWN;
    if (me || (mate.flags & F_DOWN)) {                      // getting someone up: how it's going
        bool by = beside(), slow = me ? mate.flags & F_BUSY : coolT > 0;
        gfx_fillRect(22, 33, 84, 18, 0); gfx_rect(22, 33, 84, 18, by ? slow ? 12 : 9 : 13);
        middle(36, !by ? me ? "YOU ARE DOWN" : "GET CLOSER" : slow ? "SLOW: SHOOTING" : "GETTING UP", by || (t60 & 16) ? 8 : 13);
        bar(26, 43, 76, me ? revive : mate.up, UP, slow ? 12 : 9);
    }
    if (mate.flags & F_PAUSE) middle(70, "COWORKER ON BREAK", 12);
    if (nearL >= 0 && !showT) {
        if (!busy) {
            card(5, 31, nearG, &guns[cur]);
            text35(97, 79, "B TAKE", 12);
            showGun(nearG, 34, 55, (uint16_t)(16384 + (sin14((uint16_t)(t60 * 260)) >> 1)), 256);
        } else {                                            // in a fight: one line, out of the way
            char b[24];
            uint8_t c = RARITY_C[nearG.rarity];
            gfx_fillRect(2, VH - 11, 124, 10, 0); gfx_rect(2, VH - 11, 124, 10, c);
            gunName(nearG, b); text35(5, VH - 8, b, c); text35(100, VH - 8, "B TAKE", 12);
        }
    } else if (showT > 6) {
        char b[24];
        gunName(guns[cur], b);
        int w = text35Width(b) + 6;
        gfx_fillRect(64 - w / 2, 92, w, 9, 0); text35(67 - w / 2, 94, b, RARITY_C[guns[cur].rarity]);
    }
    if (leaving && screen == PLAY && !msgT) {
        char b[24], *e; memcpy(b, "GRAB YOUR LOOT. ", 16); e = num(b + 16, gap / 60 + 1); *e = 0;
        int w = text35Width(b) + 6; gfx_fillRect(54 - w / 2, 5, w, 9, 0); text35(57 - w / 2, 7, b, 12);
    }
    if (msgT) {                                             // clear of the radar, or under it
        int w = text35Width(msg) + 6, x = w > 104 ? 64 - w / 2 : 54 - w / 2, y = w > 104 ? 22 : 5;
        gfx_fillRect(x, y, w, 9, 0); text35(x + 3, y + 2, msg, msgC);
    }
}
static void drawTitle() {
    gfx_fillRect(0, VH, 128, 22, 0); gfx_hline(0, VH, 128, 15);
    char b[24];
    gunName(nearG, b);
    showGun(nearG, 64, 62, (uint16_t)(t60 * 330), 400);
    gfx_fillRect(0, 6, 128, 27, 0); gfx_hline(0, 6, 128, 12); gfx_hline(0, 32, 128, 12);
    gfx_textScaled(18, 11, "GUNN CO.", 5, 2); gfx_textScaled(17, 10, "GUNN CO.", 12, 2);
    middle(26, "PRODUCT TESTING DIVISION", 14);
    middle(VH - 9, b, RARITY_C[nearG.rarity]);
    if (screen == LOBBY) { middle(VH + 5, msg, msgC); middle(VH + 14, "B BACK", 14); return; }
    if (t60 & 32) middle(VH + 5, "A CLOCK IN   B WITH A COWORKER", 8);
    if (best) { char *e; memcpy(b, "BEST WAVE ", 10); e = num(b + 10, best); *e = 0; middle(VH + 14, b, 14); } else middle(VH + 14, "SAFETY: NOT OUR DEPARTMENT", 15);
}

#if CHGAME_DEBUG
static bool robot;                                          // A: plays by itself, badly on purpose
static uint32_t robotT;
static void robotPlays(uint8_t &held, uint8_t &hits) {
    held = hits = 0;
    if (screen == DEAD) { if (deadT > 61 && !guest) { char b[80]; snprintf(b, sizeof b, "R wave=%d kills=%d level=%d secs=%d gun=%s dps=%d", wave, kills, level, (int)((t60 - robotT) / 60), FAMILY[guns[cur].fam], gunDps(guns[cur])); dbg::print(b); dbg::print("\n"); robotT = t60; hits = A_BUTTON; } return; }
    const Mob *t = nullptr; int bd = 1 << 20;
    for (const Mob &m : mob) if (m.on && m.sees) { int d = far(m.x - px, m.y - py); if (d < bd) { bd = d; t = &m; } }
    if (nearL >= 0 && gunDps(nearG) > gunDps(guns[cur]) && (t60 & 31) == 0) hits |= B_BUTTON;
    if (!t) { held = (t60 / 90) & 1 ? RIGHT_BUTTON : UP_BUTTON; return; }
    int sx, z;
    static uint8_t lag; static uint8_t plan;
    if (++lag > 9) { lag = 0; plan = 0; if (!project(t->x, t->y, sx, z)) plan = RIGHT_BUTTON; else { if (sx < 58) plan = LEFT_BUTTON; if (sx > 70) plan = RIGHT_BUTTON; if (sx > 48 && sx < 80) plan |= A_BUTTON; if (z < 9000) plan |= DOWN_BUTTON; } }
    held = plan;
}
extern uint16_t mostFaces, mostCorners, lost;
static bool hook(char c, const char *args) {
    switch (c) {
    case 'G': { char b[180]; snprintf(b, sizeof b, "L%d%d run=%d site=%d scr=%d wave=%d kills=%d best=%d hp=%d lv=%d mobs=%d near=%d gun=%d/%d faces=%d corners=%d lost=%d", linked, guest, run, site, screen, wave, kills, best, hp, level,
                mob[0].on + mob[1].on + mob[2].on + mob[3].on + mob[4].on, nearL, guns[cur].fam, guns[cur].rarity, mostFaces, mostCorners, lost); dbg::print(b); dbg::print("\n"); return true; }
    case 'E': { int f = dbg::parseNum(args, 10), r = dbg::parseNum(args, 10), k = dbg::parseNum(args, 10); do rollGun(guns[cur], findSeed(r), level); while (guns[cur].fam != f || guns[cur].rarity < r || (k && guns[cur].quirk != k)); { int c0 = dbg::parseNum(args, 10); if (c0) { guns[cur].clip = (uint8_t)(c0 % 10 - 1); guns[cur].scope = (uint8_t)(c0 / 10 % 10 - 1); if (c0 > 99) guns[cur].stock = (uint8_t)(c0 / 100 % 10 - 1); if (c0 > 999) guns[cur].noun = (uint8_t)(c0 / 1000 - 1); } } showT = 0; reload = 0; return true; }   // E family rarity quirk look (1111-5433: name, stock, scope, clip)
    case 'V': showT = 34; return true;                      // V: the gun on show
    case 'M': { int k = dbg::parseNum(args, 10); for (Mob &m : mob) if (!m.on) { m = {}; m.kind = (uint8_t)k; m.hp = m.full = 900; m.x = (uint16_t)(px + (cos14(pa) * 7 >> 4) + (sin14(pa) >> 2)); m.y = (uint16_t)(py + (sin14(pa) * 7 >> 4) - (cos14(pa) >> 2)); m.cool = 200; m.on = true; break; } mug = { (uint16_t)(px + (cos14(pa) * 6 >> 4)), (uint16_t)(py + (sin14(pa) * 6 >> 4)), true }; return true; }     // M kind: one in front of you
    case 'B': offerPerks(); return true;
    case 'T': goTo((uint8_t)dbg::parseNum(args, 10)); return true;
    case 'W': wave = (uint8_t)(dbg::parseNum(args, 10) - 1); for (Mob &m : mob) m.on = false; gap = 0; newWave(); return true;
    case 'D': drop(px + (cos14(pa) >> 2) + (cos14(pa) >> 5), py + (sin14(pa) >> 2) + (sin14(pa) >> 5), findSeed(dbg::parseNum(args, 10)), level); return true;
    case 'A': robot = !robot; robotT = t60; return true;
    case 'H': hp = (int16_t)dbg::parseNum(args, 10); return true;
    case 'F': {                                             // F: many guns, every way round: the most faces, by family, held and on show
        for (int f = 0; f < 6; f++) for (int w = 0; w < 2; w++) {
            mostFaces = mostCorners = 0;
            Gun g;
            for (int i = 0; i < 1500; i++) {
                do rollGun(g, findSeed(i & 3 ? 4 : 0), 1); while (g.fam != f);
                Pose p; memset(&p, 0, sizeof p);
                p.whole = w; p.yaw = (uint16_t)fx::rnd(); p.pitch = (uint16_t)fx::rndRange(-3000, 9000); p.roll = (uint16_t)fx::rndRange(-6000, 6000);
                p.z = w ? 1300 : fx::rndRange(240, 700); p.x = w ? 0 : 100; p.y = w ? 0 : -100;
                gunPrepare(g, p);
            }
            char b[60]; snprintf(b, sizeof b, "F fam=%d show=%d faces=%d corners=%d", f, w, mostFaces, mostCorners); dbg::print(b); dbg::print("\n");
        }
        return true;
    }
    case 'O': ouch(dbg::parseNum(args, 10)); return true;
    }
    return false;
}
#endif

void setup() {
    chgame.boot();
    dbg::begin("GNCO 0.7");
    gfx_begin(GFX_DIV2, GFX_12BPP);
    audio::begin(SOUNDS, sizeof SOUNDS / sizeof SOUNDS[0]);
    chgame.setFrameRate(250);                               // as fast as it will go
    goTo(0);
    rollGun(nearG, findSeed(2), 1);
#if CHGAME_DEBUG
    dbg::hook = hook;
#endif
}

void loop() {
    static uint32_t last, owed;
    static uint8_t pend, frames;
    static uint32_t since;
    static bool calling;                                    // the radio starts once the screen says so
    dbg::poll();
    if (!chgame.nextFrame()) return;
    chgame.pollButtons();
    dbg::markUpdateStart();
    uint32_t t0 = micros(), el = t0 - last;
    last = t0;
    if (el > 100000) el = 16667;
    owed += el;
    if (el / 100 > slowest) slowest = (uint16_t)(el / 100);
    if (++frames == 60) { meanMs = (uint16_t)((t0 - since) / 6000); since = t0; frames = 0; shownSlow = slowest; slowest = 0; }
    pend |= chgame.justPressedMask();
    // The last frame is still on its way to the screen: use the time.
    if (linked || screen == LOBBY) {
        if (calling) { calling = false; if (lora::begin()) { nonce = (uint16_t)lora::entropy(); mateNonce = 0; for (int i = nonce & 255; i; i--) fx::rnd(); say("CALLING...", 12); } else say("NO RADIO FOUND.", 13); last = micros(); }
        else if (msgC != 13 || linked) net();
    }
    if (mate.flags & F_PAUSE) owed = 0;
    if (screen == TITLE || screen == LOBBY) {
        while (owed >= 16667) { owed -= 16667; t60++; pa += 24; if (t60 % 240 == 0) rollGun(nearG, findSeed(1), 1); }
        if (screen == LOBBY) { if (pend & B_BUTTON) screen = TITLE; }
        else if (pend & (A_BUTTON | START_BUTTON)) { audio::sfx(FX_TAKE); start(); }
        else if (pend & B_BUTTON) { screen = LOBBY; calling = true; say("PLUGGING IN THE PHONE...", 12); audio::sfx(FX_CLICK); }
        pend = 0;
    } else if (screen == PAUSE) {
        owed = 0;
        if (pend & START_BUTTON) screen = PLAY;
        if (pend & SELECT_BUTTON) numbers = !numbers;
        if (pend & B_BUTTON) { if (linked) { for (int i = 0; i < 4; i++) { delay(60); tell(F_BYE); } linked = guest = false; } goTo(0); wave = 0; screen = TITLE; rollGun(nearG, findSeed(1), 1); }
        pend = 0;
    } else if (screen == BENEFITS) {
        while (owed >= 16667) { owed -= 16667; t60++; if (deadT < 1000) deadT++; }
        if (picked) pend = 0;
        if (pend & UP_BUTTON) { pickd = (uint8_t)((pickd + 2) % 3); audio::sfx(FX_CLICK); }
        if (pend & DOWN_BUTTON) { pickd = (uint8_t)((pickd + 1) % 3); audio::sfx(FX_CLICK); }
#if CHGAME_DEBUG
        if (robot && deadT > 60) { pickd = (uint8_t)(t60 % 3); pend = A_BUTTON; }
#endif
        if ((pend & A_BUTTON) && deadT > 30 && !picked) {
            perk[offer[pickd]]++;
            if (offer[pickd] == DENTAL) heal(25);
            picked = true; audio::sfx(FX_CLICK);
        }
        if (picked && !guest && (!linked || (mate.flags & F_PICKED))) nextSite((uint8_t)((site + 1) % SITES));
        pend = 0;
    } else {
        if (screen == PLAY && (pend & START_BUTTON)) { screen = PAUSE; pend = 0; owed = 0; }
        if (screen == DEAD && deadT > 60 && !guest && (pend & (A_BUTTON | START_BUTTON))) { pend = 0; start(); }
        for (int i = 0; owed >= 16667 && i < 6; i++) {
            owed -= 16667;
            uint8_t held = chgame.buttons();
#if CHGAME_DEBUG
            if (robot) { robotPlays(held, pend); if (screen == DEAD && pend && !guest) { pend = 0; start(); } }
#endif
            step(held, pend); pend = 0;
        }
    }
    audio::update(); pal::tick();
    uint16_t aim = pa;
    if (shake && screen != PAUSE) pa += (uint16_t)fx::rndRange(-70 * shake, 70 * shake + 1);    // the view jolts for this frame
    castWalls();
    bool front = screen == TITLE || screen == LOBBY;
    if (!front) { Pose p; holdGun(p); gunPrepare(guns[cur], p); }
    gfx_wait();
    dbg::markRenderStart();
    pal::commit();
    if ((chgame.frameCount & 15) == 0) { int a = (py >> 12) * 16 + (px >> 12), b = (mate.y >> 12) * 16 + (mate.x >> 12); flow(mateUp() && screen == DOWN ? b : a, mateUp() ? b : a); }
    drawWalls();
    if (front) drawTitle(); else drawPlay();
    pa = aim;
    dbg::markRenderEnd();
    gfx_flushAsync();
}
