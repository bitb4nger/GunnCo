// The radio: an Ebyte E220 (T22S or T22D) on the expansion header, wired as
// for Vector Zone, and set up the same way.
//   TX (PA2) -> RXD   RX (PA3) <- TXD   GPIO1 (PC0) -> M0   GPIO2 (PC3) -> M1
//   GPIO3 (PA0) <- AUX   3V3 -> VCC   GND -> GND
// On the air a packet is B6, length, the bytes, a CRC-8.
#pragma once
#include <stdint.h>
namespace lora {
constexpr int MOST = 36;                    // bytes in a packet
bool begin();                               // about two seconds; false: nothing answered
bool send(const uint8_t *p, int n);         // false: still sending the last one
int recv(uint8_t *out);                     // a good packet's length, or 0
uint32_t entropy();                         // different on every console
}
