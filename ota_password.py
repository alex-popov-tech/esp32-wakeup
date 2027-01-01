# Reads OTA_PASSWORD from include/secrets.h and hands it to espota, so the password
# lives in one git-ignored place instead of platformio.ini.
import re
from pathlib import Path

Import("env")  # noqa: F821 (provided by PlatformIO)

secrets = Path(env.subst("$PROJECT_INCLUDE_DIR")) / "secrets.h"
match = re.search(r'#define\s+OTA_PASSWORD\s+"([^"]*)"', secrets.read_text()) if secrets.exists() else None

if not match or match.group(1).startswith("YOUR_"):
    print("ota_password.py: OTA_PASSWORD is not set in include/secrets.h, the upload will be refused")
else:
    env.Append(UPLOAD_FLAGS=["--auth=" + match.group(1)])
