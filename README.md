# Sleep trainer clock for ESP32-S3-Touch-LCD-2.1

This is an open-source kids' sleep trainer clock built for the Waveshare ESP32-S3-Touch-LCD-2.1 (2.1" 480×480 round IPS touch display). It helps young children see when it is time to sleep, nap, or get up.

You configure your images, timers, transitions, brightness, and optional Wi-Fi/MQTT settings in a local web interface, then flash the board over USB in one click. You do not need to install an IDE or recompile C++ code to change images or credentials.

## Features

- `Day` and `Night` modes are always active, with optional `Nap` and `Evening` modes that you can enable or disable individually, plus `Off`.
- Drag and drop PNG, JPG, or WebP images with zoom, background color, and a 480×480 circular preview, or use the built-in royalty-free illustrations.
- In manual (vacation) mode, a short tap cycles through the active modes (`Day`, `Nap`, `Evening`, `Night`, `Off`). Each mode has its own timer and target state (for example, `Day` 2h to `Off`, `Evening` 30m to `Night`, `Night` 11h to `Day`, or custom loops like `Day` to `Nap` to `Day`).
- In automatic mode, the clock connects to Wi-Fi and subscribes to an MQTT topic (works with Home Assistant, Node-RED, etc.). It expects a JSON payload:
  ```json
  {"image": "day", "brightness": 15}
  ```
  Accepted values for `image` (or `mode`) are `day`, `nap`, `evening`, `night`, and `off`. `brightness` is optional (`1` to `100`).
- Holding the screen for 3 seconds switches between manual and MQTT mode. You can disable this toggle in the settings.
- Three USB flash options are available:
  - Install Clock: flashes the firmware, configuration, and images.
  - Update Config & Images: updates settings and active images in about 5 seconds without reflashing the firmware.
  - Update Images Only (Keep Config): updates only the image slots you loaded in the current session without touching the Wi-Fi, MQTT, or timer settings already stored on the clock.
- You can export and import your full configuration as a `.json` file.
- `esptool-js` is bundled locally in `web/vendor/`, so the web configurator works offline and your images and Wi-Fi/MQTT credentials stay in your browser.

## Hardware

- Waveshare ESP32-S3-Touch-LCD-2.1 (16MB Flash, 8MB PSRAM, ST7701 480×480 display, CST820 touch)
- USB-C data cable
- A 3D-printed case or stand

## Local testing (without GitHub Pages)

The Web Serial API works on `http://localhost` in Chrome, Edge, and Brave.

### 1. Build the firmware (one-time)

Install [PlatformIO CLI](https://platformio.org/install/cli) (`brew install platformio` on macOS), then run:

```bash
./scripts/build-firmware.sh
```

This compiles the firmware and copies `bootloader.bin`, `partitions.bin`, `boot_app0.bin`, and `firmware.bin` into `web/firmware/`.

### 2. Start the local web UI

```bash
./web/serve.sh
```

Open `http://localhost:8080` in Chrome, Edge, or Brave:

1. Drop your images (or keep the default illustrations to test).
2. Set your modes, timers, transitions, brightness, and optional Wi-Fi/MQTT settings.
3. Plug in the ESP32-S3 over USB-C and click Install Clock.

## Deploying to GitHub Pages

1. Push this repository to GitHub (`main` branch).
2. In Settings > Pages > Build and deployment, select GitHub Actions.
3. On each push to `main`, [.github/workflows/build-and-deploy.yml](.github/workflows/build-and-deploy.yml) builds the firmware with PlatformIO and publishes the web flasher to your GitHub Pages URL.

## Technical overview

| Component | Purpose |
|---|---|
| `firmware/` | PlatformIO project (Arduino ESP32 3.3 / ESP-IDF 5.5 and LVGL 8.4). Contains no images and no secrets. |
| `firmware/partitions.csv` | `app0` partition (3MB at `0x10000`) and custom `clockdata` partition (2MB at `0x310000`). |
| `clockdata` binary format | 16-byte header (`"SCLK"`), `config.json` (up to 4KB), and 4 raw 480×480 RGB565 images at 4KB-aligned offsets (`0x001000`, `0x072000`, `0x0E3000`, `0x154000`), memory-mapped directly from Flash via `esp_partition_mmap()`. |
| `web/` | Static web UI (plain HTML, CSS, JS, and vendored `esptool-js`): Canvas circular crop to RGB565 LE and one-click USB flashing via the Web Serial API. |

## License

MIT License. See [LICENSE](LICENSE).
