# Esp32 Sandbox for iPhone

Runs real ESP32 firmware (`.bin`) on virtual boards with screens, buttons and other parts. By [Danutz DIY](https://danutz-diy.com).

**Install:** download `Esp32Sandbox.ipa` from Releases and install it with [Sideloadly](https://sideloadly.io). iOS 15 or later. With a free Apple ID it has to be installed again every 7 days; projects stay if you install over the old one.

**Problems:** in the Files app, open *On My iPhone > Esp32 Sandbox* and send `log.txt` (or `log-before.txt` after a crash).

**Build:** every push builds the app on GitHub, see `.github/workflows/ipa.yml`. On a Mac: `ios/deps.sh ios`, `ios/qemu.sh`, `ios/engine.sh ios`, `ios/app.sh`.

**License:** the emulator is [Espressif's QEMU](https://github.com/espressif/qemu) with the patches in `ios/patches`, under GPL-2.0, and so is the app as a whole (`COPYING`). Other parts are listed in `licenses`.
