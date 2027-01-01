// Raw presence input: the OUT pin of the LD2410C radar.
// Debounce and the absence timeout live in the state machine in main.cpp.
#pragma once

namespace presence {

void begin();
bool raw();   // true = the radar sees someone

}  // namespace presence
