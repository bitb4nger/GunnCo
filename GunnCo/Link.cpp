// See Link.h. What the bench tests for Vector Zone taught is kept: M1 (PC3)
// goes through the WCH library, the settings are written in one saved command,
// with 50 ms of quiet between commands, and the first packet after leaving
// config mode is lost, so one is thrown away.
#pragma GCC optimize("Os")
#include "Link.h"
#ifndef CHSIM
#include <Arduino.h>
#include <string.h>

static const uint8_t RING = 128;
static volatile uint8_t ring[RING], head, tail;
static volatile uint8_t txAt, txN;
static uint8_t tx[lora::MOST + 3];

extern "C" void USART2_IRQHandler(void) __attribute__((interrupt));
extern "C" void USART2_IRQHandler(void) {
    uint32_t s = USART2->STATR;
    if (s & (USART_FLAG_RXNE | USART_FLAG_ORE)) {           // reading both clears an overrun too
        uint8_t c = (uint8_t)USART2->DATAR, n = (head + 1) & (RING - 1);
        if ((s & USART_FLAG_RXNE) && n != tail) { ring[head] = c; head = n; }
    }
    if ((USART2->CTLR1 & USART_CTLR1_TXEIE) && (s & USART_FLAG_TXE)) {
        if (txAt < txN) USART2->DATAR = tx[txAt++];
        else USART2->CTLR1 &= (uint16_t)~USART_CTLR1_TXEIE;
    }
}

namespace lora {

static int rx() {
    if (head == tail) return -1;
    uint8_t c = ring[tail];
    tail = (tail + 1) & (RING - 1);
    return c;
}
static void push(int n) { txAt = 0; txN = (uint8_t)n; USART2->CTLR1 |= USART_CTLR1_TXEIE; }
static void idle() { for (int i = 0; i < 1000 && digitalRead(PA0) == LOW; i++) delay(1); }
static void mode(bool config) {
    idle();
    GPIO_WriteBit(GPIOC, GPIO_Pin_3, config ? Bit_SET : Bit_RESET);
    digitalWrite(PC0, config ? HIGH : LOW);
    delay(15);
    idle();
}
// Sends tx's first n bytes; the answer (as long as want) goes in tx too.
static bool command(int n, int want) {
    idle();
    delay(50);
    tail = head;
    push(n);
    delay(n + 5);                                           // (a byte takes 1.04 ms)
    int got = 0;
    for (int i = 0; i < 300 && got < want; i++) {
        for (int c; got < want && (c = rx()) >= 0;) tx[got++] = (uint8_t)c;
        delay(1);
    }
    return got == want && tx[0] == 0xC1;
}

bool begin() {
    // 9600 baud, 62.5k on the air; 10 dBm; channel 65: 915.125 MHz; transparent.
    static const uint8_t WANT[8] = { 0, 0, 0x67, 0x03, 65, 0x03, 0, 0 };
    pinMode(PC0, OUTPUT); digitalWrite(PC0, LOW);
    pinMode(PA0, INPUT_PULLUP);
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC;
    RCC->APB1PCENR |= RCC_APB1Periph_USART2;
    GPIO_InitTypeDef g;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    g.GPIO_Pin = GPIO_Pin_3; g.GPIO_Mode = GPIO_Mode_Out_PP; GPIO_Init(GPIOC, &g);
    g.GPIO_Mode = GPIO_Mode_IPU; GPIO_Init(GPIOA, &g);
    g.GPIO_Pin = GPIO_Pin_2; g.GPIO_Mode = GPIO_Mode_AF_PP; GPIO_Init(GPIOA, &g);
    NVIC_DisableIRQ(USART2_IRQn);
    head = tail = txAt = txN = 0;
    USART2->CTLR2 = 0; USART2->CTLR3 = 0;                   // 8N1, no flow control
    USART2->BRR = 48000000 / 9600;
    USART2->CTLR1 = USART_CTLR1_UE | USART_CTLR1_TE | USART_CTLR1_RE | USART_CTLR1_RXNEIE;
    NVIC_EnableIRQ(USART2_IRQn);
    delay(100);

    mode(true);
    tx[0] = 0xC1; tx[1] = 0; tx[2] = 6;
    bool ok = command(3, 9);
    if (ok && memcmp(tx + 3, WANT, 6)) {
        tx[0] = 0xC0; tx[1] = 0; tx[2] = 8; memcpy(tx + 3, WANT, 8);
        ok = command(11, 11) && !memcmp(tx + 3, WANT, 6);
    }
    mode(false);
    if (!ok) return false;
    delay(1000);
    idle();
    memset(tx, 0, 3); push(3);
    delay(100);
    tail = head;
    return true;
}

static uint8_t crc8(uint8_t c, uint8_t b) {
    c ^= b;
    for (int i = 0; i < 8; i++) c = (uint8_t)(c << 1 ^ (c & 128 ? 7 : 0));
    return c;
}
bool send(const uint8_t *p, int n) {
    if (txAt < txN) return false;
    tx[0] = 0xB6; tx[1] = (uint8_t)n; memcpy(tx + 2, p, (size_t)n);
    uint8_t c = 0;
    for (int i = 1; i < n + 2; i++) c = crc8(c, tx[i]);
    tx[n + 2] = c;
    push(n + 3);
    return true;
}
int recv(uint8_t *out) {                                    // a packet can come in pieces
    static uint8_t in[MOST], n, at, crc;                    // at: 0 hunting, 1 the length, then the bytes and the CRC
    for (int c; (c = rx()) >= 0;) {
        if (!at) { at = c == 0xB6; continue; }
        if (at == 1) { if (c < 1 || c > MOST) { at = 0; continue; } n = (uint8_t)c; crc = crc8(0, n); at = 2; continue; }
        if (at < n + 2) { in[at++ - 2] = (uint8_t)c; crc = crc8(crc, (uint8_t)c); continue; }
        at = 0;
        if (c == crc) { memcpy(out, in, n); return n; }
    }
    return 0;
}
uint32_t entropy() {
    const volatile uint32_t *id = (const volatile uint32_t *)0x1FFFF7E8;       // the chip's own number
    return (id[0] ^ id[1] * 2654435761u ^ id[2] * 40503u) + micros() * 7919u;
}
}
#else
// The simulator: two of them, joined by a pair of sockets in $GC_LINK and kept
// in step, 5 ms of game time at a time. $GC_NODE is 0 or 1; $GC_DROP loses
// that many packets in a hundred; $GC_MUTE=a,b loses all between those seconds.
// A packet takes 60 ms and two at once spoil each other, as on the air.
#include <Arduino.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
namespace lora {
struct Pkt { uint32_t at; uint8_t n, b[MOST]; };
static int fd = -1, node; static uint32_t ticks, base, lastTx; static Pkt q[8]; static int nq; static bool gone;
static uint32_t now() { return (uint32_t)(micros() - base) / 5000; }
static void all(void *p, size_t n, bool out) {
    uint8_t *b = (uint8_t *)p;
    while (n && !gone) { ssize_t k = out ? ::send(fd, b, n, MSG_NOSIGNAL) : ::recv(fd, b, n, 0); if (k <= 0) { gone = true; return; } b += k; n -= (size_t)k; }
}
static Pkt out; static bool has;
static void sync() {
    while (ticks < now() && !gone) {
        ticks++;
        Pkt in; memset(&in, 0, sizeof in);
        if (!has) out.n = 0;
        out.at = ticks + 12; has = false;
        all(&out, sizeof out, true); all(&in, sizeof in, false);
        if (gone || !in.n) continue;
        static int drop = getenv("GC_DROP") ? atoi(getenv("GC_DROP")) : 0; static float a = -1, b = -1; static bool once;
        if (!once) { once = true; if (getenv("GC_MUTE")) sscanf(getenv("GC_MUTE"), "%f,%f", &a, &b); srand(node + 5); }
        bool lost = rand() % 100 < drop || (ticks / 200.f > a && ticks / 200.f < b) || (lastTx && ticks - lastTx < 2);
        if (!lost && nq < 8) q[nq++] = in;
    }
}
bool begin() {
    const char *p = getenv("GC_LINK"); if (!p) return false;
    node = atoi(getenv("GC_NODE"));
    base = micros(); ticks = lastTx = 0; nq = 0;
    if (fd >= 0) return true;
    sockaddr_un a; memset(&a, 0, sizeof a); a.sun_family = AF_UNIX; strcpy(a.sun_path, p);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (!node) { unlink(p); int s = fd; bind(s, (sockaddr *)&a, sizeof a); listen(s, 1); fd = accept(s, nullptr, nullptr); }
    else for (int i = 0; i < 600 && connect(fd, (sockaddr *)&a, sizeof a); i++) usleep(50000);
    return true;
}
bool send(const uint8_t *p, int n) { sync(); if (has) return false; has = true; out.n = (uint8_t)n; memcpy(out.b, p, (size_t)n); lastTx = ticks; return true; }
int recv(uint8_t *o) {
    sync();
    if (!nq || q[0].at > ticks) return 0;
    int n = q[0].n; memcpy(o, q[0].b, (size_t)n); nq--; memmove(q, q + 1, sizeof(Pkt) * (size_t)nq);
    return n;
}
uint32_t entropy() { return 7777u + 31337u * (uint32_t)atoi(getenv("GC_NODE")); }
}
#endif
