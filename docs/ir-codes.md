# LG TV IR codes

Remote: **LG Magic Remote** (pointer). Most buttons go over Bluetooth. Power is expected to go over IR, because the TV's Bluetooth is off in standby.
Mac input: **HDMI2**.

## Published LG discrete codes (fallback)

Protocol **NEC, 32 bits**, LG TV address `0x04`. Send with `IRsend::sendNEC(value, 32)`.
The 32-bit value is the address and command bytes, each sent LSB-first and followed by its inverse.

| Function | LG command | NEC 32-bit value | Status |
|---|---|---|---|
| Power toggle | `0x08` | `0x20DF10EF` | do **not** use in the wake sequence |
| **Power ON (discrete)** | `0xC4` | `0x20DF23DC` | ✅ verified 2026-12-05 |
| Power OFF (discrete) | `0xC5` | `0x20DFA35C` | ✅ verified 2026-12-05 |
| Input (cycle) | `0x0B` | `0x20DFD02F` | unverified |
| HDMI1 | `0xCE` | `0x20DF738C` | ✅ verified 2026-12-05 |
| **HDMI2 (Mac)** | `0xCC` | `0x20DF33CC` | ✅ verified 2026-12-05 |
| HDMI3 | `0xE9` | `0x20DF9768` | ✅ verified 2026-12-05 |

Verified on this TV with the transmitter from the README (TSAL6400 + 2N3904 from 5 V). Input (cycle) is still untested and not needed.

Notes:
- Discrete power-on from standby works on most webOS TVs. If it doesn't, check the TV's Quick Start+ / standby setting.
- If the TV ignores `HDMI2` while it's still booting, increase `TV_BOOT_DELAY_MS` in `include/config.h`.

## Captured from the Magic Remote

Skipped. The published discrete codes work, so capturing wasn't needed.
