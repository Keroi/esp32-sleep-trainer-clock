#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"
PORT="${1:-8080}"
echo "Web UI available at: http://localhost:${PORT}"
echo "Open this URL in Chrome, Edge, or Brave to flash your ESP32 via USB."
python3 -m http.server "${PORT}"
