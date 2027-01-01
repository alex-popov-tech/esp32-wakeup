#include "ir.h"

#include <IRremoteESP8266.h>
#include <IRsend.h>

#include "config.h"
#include "log.h"

namespace ir {

static IRsend irsend(PIN_IR_TX);

void begin() { irsend.begin(); }

void send(const char *name, uint32_t code) {
  LOGF("IR  send %s (NEC 0x%08lX)", name, (unsigned long)code);
  irsend.sendNEC(code, 32);
}

}  // namespace ir
