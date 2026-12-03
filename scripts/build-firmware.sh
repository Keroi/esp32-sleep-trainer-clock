#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
FW_DIR="${ROOT_DIR}/firmware"
OUT_DIR="${ROOT_DIR}/web/firmware"
BUILD_DIR="${FW_DIR}/.pio/build/waveshare_esp32s3_lcd_21"

if ! command -v pio >/dev/null 2>&1; then
  echo "PlatformIO CLI ('pio') not found."
  echo "Install it via: brew install platformio  (or: pipx install platformio)"
  exit 1
fi

echo "==> Building PlatformIO firmware..."
(cd "${FW_DIR}" && pio run)

mkdir -p "${OUT_DIR}"
cp "${BUILD_DIR}/bootloader.bin" "${OUT_DIR}/bootloader.bin"
cp "${BUILD_DIR}/partitions.bin" "${OUT_DIR}/partitions.bin"
cp "${BUILD_DIR}/firmware.bin"   "${OUT_DIR}/firmware.bin"

# Locate boot_app0.bin inside PlatformIO packages
BOOT_APP0="$(find "${HOME}/.platformio/packages" -name "boot_app0.bin" 2>/dev/null | head -n 1 || true)"
if [ -n "${BOOT_APP0}" ]; then
  cp "${BOOT_APP0}" "${OUT_DIR}/boot_app0.bin"
else
  echo "⚠️  boot_app0.bin not found in ~/.platformio/packages"
  exit 1
fi

echo "✅ Binaries copied to ${OUT_DIR}"
ls -lh "${OUT_DIR}"/*.bin
