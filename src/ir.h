// IR transmit helpers for the LG TV (NEC 32-bit, see docs/ir-codes.md).
#pragma once
#include <stdint.h>

namespace ir {

constexpr uint32_t LG_POWER_ON  = 0x20DF23DC;
constexpr uint32_t LG_POWER_OFF = 0x20DFA35C;
constexpr uint32_t LG_HDMI1     = 0x20DF738C;
constexpr uint32_t LG_HDMI2     = 0x20DF33CC;
constexpr uint32_t LG_HDMI3     = 0x20DF9768;

constexpr uint32_t TV_MAC_INPUT = LG_HDMI2;

void begin();
void send(const char *name, uint32_t code);

}  // namespace ir
