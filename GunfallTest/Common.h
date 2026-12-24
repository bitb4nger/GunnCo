#pragma once
#include <CHGame.h>
#include "Guns.h"

constexpr int VH = 106, HZ = 50;            // the view's height and its horizon
int sin14(uint16_t a);                      // a: 65536 to a turn; -16384..16384
inline int cos14(uint16_t a) { return sin14((uint16_t)(a + 16384)); }

// World.cpp
extern int32_t px, py; extern uint16_t pa;  // the player: 1/4096 tiles, 65536 to a turn
extern uint16_t colD[128];                  // each column's wall distance, 1/4096 tiles
int mapAt(int tx, int ty);
void castWalls();                           // no drawing: may run while a frame goes out
void drawWalls();
// A monster (0-2) or -1; status tints it. sx, z from project().
bool project(int32_t x, int32_t y, int &sx, int &z);
void drawMob(int kind, int sx, int z, int el, bool hurt, uint32_t t);

// Gun3D.cpp
struct Move { int16_t x, y, z; uint16_t rot; };
struct Pose { int x, y, z; uint16_t yaw, pitch, roll; int lit; Move tag[6]; };
void gunPrepare(const Gun &g, const Pose &p);   // turns and sorts the faces: no drawing
void gunDraw();
void gunTip(int &x, int &y);
extern uint16_t gunFaces;
void fillTri(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t c);
