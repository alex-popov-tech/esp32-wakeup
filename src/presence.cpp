#include "presence.h"

#include <Arduino.h>

#include "config.h"
#include "log.h"

namespace presence {

void begin() {
  pinMode(PIN_RADAR, INPUT_PULLDOWN);   // reads 'empty' if unplugged
  LOGF("Presence: radar OUT on GPIO%d", PIN_RADAR);
}

bool raw() { return digitalRead(PIN_RADAR) == HIGH; }

}  // namespace presence
