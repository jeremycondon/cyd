# CYD

Firmware for ESP32 "Cheap Yellow Display" boards.
Needs [uv](https://docs.astral.sh/uv/); PlatformIO is fetched on first use.

## First flash (USB, once per board)
1. `make keygen` on a new machine only. It creates the signing key and `firmware/secrets.ini`.
   If you already have a key, restore it instead (below).
2. `make flash PORT=/dev/cu.usbserial-110`
3. Join WiFi `cyd-setup` on a phone, open `192.168.4.1`, choose your WiFi and a device name
   (lowercase letters, digits, hyphens). Leave the bridge URL blank for now.
   The setup network is open, so use it briefly.

Hold BOOT for 5 seconds while running to clear WiFi and settings.

## Update over WiFi
`make push DEVICE=cyd-desk PKG=desk` (or `PKG=rack`, the default) builds, signs and sends. A name becomes `<name>.local`; an IP address also works.
An image is kept only once it joins WiFi. One that crashes or cannot join within 10 minutes rolls back.
Pushing fails with an error if the device refuses the image.

## Signing key
`~/.config/cyd/ota_private.pem` is not in git. Back it up together with `firmware/secrets.ini`.
Devices accept only images signed with it: if it is lost, every device needs a USB reflash with a new key.

## Tests
`make test` runs the logic tests on this machine. Firmware builds with `-DOTA_TEST_CRASH` or
`-DOTA_TEST_NO_WIFI` (via `PLATFORMIO_BUILD_FLAGS`) exist to check rollback on hardware.
