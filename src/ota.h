// ArduinoOTA: flash over Wi-Fi as HOSTNAME.local (pio run -e node_ota -t upload).
// Needs OTA_PASSWORD in include/secrets.h; without it OTA stays disabled.
#pragma once

namespace ota {

void loop();   // starts OTA once Wi-Fi is up, then handles uploads

}  // namespace ota
