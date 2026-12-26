#pragma once
#include <CHGame.h>

constexpr int VH = 106, HZ = 50;            // the view's height and its horizon
int sin14(uint16_t a);                      // a: 65536 to a turn; -16384..16384
inline int cos14(uint16_t a) { return sin14((uint16_t)(a + 16384)); }

// Arms.cpp: a gun is a number and a level; everything else is worked out from them.
enum Family : uint8_t { PISTOL, SMG, RIFLE, SHOTGUN, SNIPER, LAUNCHER };
enum Element : uint8_t { PLAIN, FIRE, SHOCK, ICE, ACID };
enum Quirk : uint8_t { NONE, SPLIT, THIRSTY, GOSSIP, TANTRUM, REFUND, BULLY };     // legendaries only
struct Gun {
    uint32_t seed;
    uint16_t dmg;                           // a pellet's
    uint8_t lv, rarity, fam, el, quirk, pellets, spread;    // spread: pixels either way
    uint8_t rate, mag, left;                // shots in 10 s... rate: tenths of a shot a second
    uint8_t colour, barrel, clip, scope, stock, pre, noun;
};
void rollGun(Gun &g, uint32_t seed, uint8_t lv);
uint32_t findSeed(uint8_t minRarity);       // a random gun at least this rare
int gunDps(const Gun &g);
void gunName(const Gun &g, char *out);      // up to 20 letters and a 0
extern const char *const RARITY[5], *const FAMILY[6], *const ELEMENT[5], *const QUIRK[7];
extern const uint8_t RARITY_C[5], ELEMENT_C[5];

// World.cpp
extern int32_t px, py; extern uint16_t pa;  // the player: 1/4096 tiles, 65536 to a turn
extern uint16_t colD[128];                  // each column's wall distance, 1/4096 tiles
constexpr int SITES = 4;
void setMap(int site);
int mapAt(int tx, int ty);
void castWalls();                           // no drawing: may run while a frame goes out
void drawWalls();
bool project(int32_t x, int32_t y, int &sx, int &z);
void drawMob(int kind, int sx, int z, int el, bool hurt, uint32_t t);
void flow(int a, int b);                     // the way to tile a or b (y * 16 + x), whichever is nearer, from every tile; uses the chunk scratch
int wayFrom(int tx, int ty);                // 0-3: +x, -x, +y, -y

// Gun3D.cpp
struct Move { int16_t x, y, z; uint16_t rot; };
enum Tag : uint8_t { FIXED, SLIDE, MAG, PUMP, BOLT, DRUM };
struct Pose { int x, y, z; uint16_t yaw, pitch, roll; int lit; bool whole; Move tag[6]; };
void gunPrepare(const Gun &g, const Pose &p);   // turns and sorts the faces: no drawing
void gunDraw();
void gunTip(int &x, int &y);
int gunLong(const Gun &g);                 // its model's stretch, in sixteenths
void star(int x, int y, int r, int el, uint16_t seed, int layers, int wide = 256);
extern const uint8_t HOT[5][4];
