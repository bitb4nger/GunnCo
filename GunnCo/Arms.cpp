// The Gunn Co. catalogue: 4,294,967,296 products a level, none of them safe.
#include "Common.h"
#include <string.h>

const char *const RARITY[5] = { "COMMON", "UNCOMMON", "RARE", "EPIC", "LEGENDARY" };
const char *const FAMILY[6] = { "PISTOL", "SMG", "RIFLE", "SHOTGUN", "SNIPER", "LAUNCHER" };
const char *const ELEMENT[5] = { "", "FIRE", "SHOCK", "ICE", "ACID" };
const char *const QUIRK[7] = { "", "SPLITS EVERY SHOT", "KILLS HEAL YOU", "HITS SPREAD", "KILLS EXPLODE", "KILLS REFILL IT", "HURTS THE UNHURT" };
const uint8_t RARITY_C[5] = { 8, 9, 10, 11, 12 }, ELEMENT_C[5] = { 14, 13, 2, 10, 9 };

static const char PRE[24][10] = { "RUSTY", "TWITCHY", "GREEDY", "HEAVY", "SNEERING", "LUCKY", "FERAL", "POLITE", "CURSED", "CHUNKY",
    "NERVOUS", "ROYAL", "ANGRY", "HOLLOW", "SPITEFUL", "SMUG", "RECALLED", "UNTESTED", "LEAKY", "OVERPAID", "MOIST", "ILLEGAL", "SURPLUS", "HAUNTED" };
static const char NOUN[6][5][11] = {
    { "PEASHOOTER", "SIDEARM", "STINGER", "SNUB", "HANDSHAKE" }, { "BUZZER", "CHATTERBOX", "HOSE", "HORNET", "GOSSIPER" },
    { "LONGARM", "RATTLER", "MARSHAL", "DRUMMER", "NEGOTIATOR" }, { "DOORBELL", "BOOMSTICK", "GREETER", "WIDOWER", "KNOCKER" },
    { "NEEDLE", "TELEGRAM", "LONG WORD", "STARGAZER", "MEMO" }, { "THUMPER", "MAILBOX", "KETTLE", "OVERTIME", "SEVERANCE" } };
static const char LEG[7][9] = { "", "TWINS", "THIRSTY", "GOSSIP", "TANTRUM", "REFUND", "BULLY" };

// Damage, shots a second (tenths), magazine, pellets, spread.
static const uint8_t BASE[6][5] = { { 14, 40, 12, 1, 2 }, { 7, 100, 32, 1, 5 }, { 12, 65, 24, 1, 3 }, { 7, 16, 6, 7, 11 }, { 62, 11, 5, 1, 0 }, { 60, 14, 4, 1, 0 } };
static const uint16_t RARE_X[5] = { 256, 294, 346, 422, 538 };

static uint32_t rs;
static uint32_t next() {                    // mulberry32: the same number gives the same gun on every console
    rs += 0x6D2B79F5u;
    uint32_t t = (rs ^ rs >> 15) * (rs | 1);
    t = (t + (t ^ t >> 7) * (t | 61)) ^ t;
    return t ^ t >> 14;
}
static uint32_t upTo(uint32_t n) { return (uint32_t)((uint64_t)next() * n >> 32); }
static uint8_t rarityOf(uint32_t q) { return q < 460 ? 0 : q < 740 ? 1 : q < 895 ? 2 : q < 975 ? 3 : 4; }

void rollGun(Gun &g, uint32_t seed, uint8_t lv) {
    rs = seed;
    g.seed = seed; g.lv = lv;
    g.rarity = rarityOf(upTo(1000));        // (first: findSeed() looks at this one alone)
    g.fam = (uint8_t)upTo(6);
    const uint8_t *b = BASE[g.fam];
    uint32_t mul = (uint32_t)RARE_X[g.rarity] * (100 + 18 * (lv - 1)) / 100;
    g.dmg = (uint16_t)(b[0] * mul * (205 + upTo(103)) >> 16);
    if (!g.dmg) g.dmg = 1;
    g.rate = (uint8_t)(b[1] * (80 + upTo(46)) / 100);
    g.mag = (uint8_t)(b[2] * (75 + upTo(61)) / 100);
    if (g.mag < 2) g.mag = 2;
    g.el = upTo(100) < 25u + g.rarity * 17u ? (uint8_t)(1 + upTo(4)) : 0;
    g.colour = (uint8_t)upTo(6); g.barrel = (uint8_t)upTo(4); g.stock = (uint8_t)upTo(4); g.clip = (uint8_t)upTo(3); g.scope = (uint8_t)upTo(3);
    g.pre = (uint8_t)upTo(24); g.noun = (uint8_t)upTo(5);
    g.quirk = g.rarity == 4 ? (uint8_t)(1 + upTo(6)) : 0;
    g.pellets = b[3]; g.spread = b[4];
    if (g.quirk == SPLIT) { g.pellets *= 2; g.spread += 3; }
    g.left = g.mag;
}
uint32_t findSeed(uint8_t least) {
    for (;;) {
        uint32_t s = fx::rnd() ^ micros() << 11;
        rs = s;
        if (rarityOf(upTo(1000)) >= least) return s;
    }
}
int gunDps(const Gun &g) { return g.dmg * g.pellets * g.rate / 10; }
void gunName(const Gun &g, char *o) {
    strcpy(o, g.quirk ? LEG[g.quirk] : PRE[g.pre]);
    strcat(o, " "); strcat(o, NOUN[g.fam][g.noun]);
}
