#!/bin/bash
# Build, sign and send firmware: tools/push.sh <device-name-or-ip> [signed-image]
set -euo pipefail
cd "$(dirname "$0")/.."
device="${1:?usage: tools/push.sh <device-name-or-ip> [image]}"
key="${CYD_OTA_KEY:-$HOME/.config/cyd/ota_private.pem}"
core="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
image="${2:-}"
env_name="${CYD_ENV:-cyd28_st7789}"
if [ -z "$image" ]; then
  uvx --python 3.12 platformio run -d firmware -e "$env_name"
  image="firmware/.pio/build/$env_name/firmware.signed.bin"
  tools/sign.sh --bin "firmware/.pio/build/$env_name/firmware.bin" --key "$key" --out "$image" --hash sha256
fi
case "$device" in *.*) host="$device" ;; *) host="$device.local" ;; esac
password=$(sed -n 's/^ota_password *= *//p' firmware/secrets.ini)
[ -n "$password" ] || { echo "no ota_password in firmware/secrets.ini; run tools/keygen.sh" >&2; exit 1; }
python3 "$core/packages/framework-arduinoespressif32/tools/espota.py" -i "$host" -p 3232 -a "$password" -f "$image"
