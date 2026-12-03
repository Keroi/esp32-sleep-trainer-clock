import { ESPLoader, Transport } from "./vendor/esptool-js.bundle.js";

// =========================================================================
// Partition Layout Constants (must match firmware/include/config_store.h)
// =========================================================================
const IMG_SIZE = 480;
const IMG_BYTES = IMG_SIZE * IMG_SIZE * 2; // 460800 bytes (RGB565 LE)
const CLOCKDATA_OFFSET = 0x310000;
const SLOT_OFFSETS = {
  day: 0x001000,
  nap: 0x072000,
  evening: 0x0e3000,
  night: 0x154000,
};
const CLOCKDATA_TOTAL_SIZE = 0x154000 + IMG_BYTES; // 1853440 bytes (< 2MB partition)

const FIRMWARE_FILES = [
  { url: "./firmware/bootloader.bin", address: 0x0 },
  { url: "./firmware/partitions.bin", address: 0x8000 },
  { url: "./firmware/boot_app0.bin", address: 0xe000 },
  { url: "./firmware/firmware.bin", address: 0x10000 },
];

const SLOTS = ["day", "nap", "evening", "night"];

// Per-slot image state
const slotState = {
  day: { img: null, zoom: 1, bg: "#1e88e5" },
  nap: { img: null, zoom: 1, bg: "#4a6572" },
  evening: { img: null, zoom: 1, bg: "#6a1b4d" },
  night: { img: null, zoom: 1, bg: "#080c1a" },
};

let firmwareAvailable = false;

// =========================================================================
// UI Helpers
// =========================================================================
const logEl = document.getElementById("flash-log");
const progressWrap = document.getElementById("progress-wrap");
const progressLabel = document.getElementById("progress-label");
const progressPct = document.getElementById("progress-pct");
const progressFill = document.getElementById("progress-fill");
const btnFlashFull = document.getElementById("btn-flash-full");
const btnFlashData = document.getElementById("btn-flash-data");
const btnFlashImages = document.getElementById("btn-flash-images");
const btnDownloadData = document.getElementById("btn-download-data");
const firmwareStatusEl = document.getElementById("firmware-status");

function appendLog(msg) {
  logEl.textContent += `\n${msg}`;
  logEl.scrollTop = logEl.scrollHeight;
}

function clearLog(msg) {
  logEl.textContent = msg;
}

function setProgress(label, pct) {
  progressWrap.classList.remove("hidden");
  progressLabel.textContent = label;
  const clamped = Math.max(0, Math.min(100, Math.round(pct)));
  progressPct.textContent = `${clamped}%`;
  progressFill.style.width = `${clamped}%`;
}

function setBusy(busy) {
  btnFlashFull.disabled = busy || !firmwareAvailable || !("serial" in navigator);
  btnFlashData.disabled = busy || !("serial" in navigator);
  btnFlashImages.disabled = busy || !("serial" in navigator);
  btnDownloadData.disabled = busy;
}

// =========================================================================
// Default Royalty-Free Illustrations (drawn on 480x480 canvas)
// =========================================================================
function drawDefaultSlot(slot, ctx) {
  ctx.save();
  ctx.fillStyle = slotState[slot].bg;
  ctx.fillRect(0, 0, IMG_SIZE, IMG_SIZE);

  const cx = 240;
  const cy = 240;

  if (slot === "day") {
    // Warm sky gradient + smiling sun
    const grad = ctx.createRadialGradient(cx, cy, 40, cx, cy, 240);
    grad.addColorStop(0, "#4fc3f7");
    grad.addColorStop(1, slotState.day.bg);
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, IMG_SIZE, IMG_SIZE);

    // Sun rays
    ctx.strokeStyle = "#ffd54f";
    ctx.lineWidth = 14;
    ctx.lineCap = "round";
    for (let i = 0; i < 12; i++) {
      const a = (i * Math.PI) / 6;
      ctx.beginPath();
      ctx.moveTo(cx + Math.cos(a) * 115, cy + Math.sin(a) * 115);
      ctx.lineTo(cx + Math.cos(a) * 165, cy + Math.sin(a) * 165);
      ctx.stroke();
    }

    // Sun body
    ctx.fillStyle = "#ffeb3b";
    ctx.beginPath();
    ctx.arc(cx, cy, 92, 0, Math.PI * 2);
    ctx.fill();

    // Eyes & smile
    ctx.fillStyle = "#3e2723";
    ctx.beginPath();
    ctx.arc(cx - 28, cy - 12, 9, 0, Math.PI * 2);
    ctx.arc(cx + 28, cy - 12, 9, 0, Math.PI * 2);
    ctx.fill();
    ctx.strokeStyle = "#3e2723";
    ctx.lineWidth = 7;
    ctx.beginPath();
    ctx.arc(cx, cy + 8, 30, 0.15 * Math.PI, 0.85 * Math.PI);
    ctx.stroke();
  } else if (slot === "nap") {
    // Calm cloud + Zzz
    ctx.fillStyle = "#e2e8f0";
    ctx.beginPath();
    ctx.arc(195, 250, 62, 0, Math.PI * 2);
    ctx.arc(255, 225, 76, 0, Math.PI * 2);
    ctx.arc(315, 255, 55, 0, Math.PI * 2);
    ctx.fillRect(195, 250, 120, 62);
    ctx.fill();

    // Closed peaceful eyes
    ctx.strokeStyle = "#475569";
    ctx.lineWidth = 6;
    ctx.lineCap = "round";
    ctx.beginPath();
    ctx.arc(225, 255, 14, 0.15 * Math.PI, 0.85 * Math.PI);
    ctx.stroke();
    ctx.beginPath();
    ctx.arc(280, 255, 14, 0.15 * Math.PI, 0.85 * Math.PI);
    ctx.stroke();

    ctx.fillStyle = "#cbd5e1";
    ctx.font = "bold 36px sans-serif";
    ctx.fillText("z", 335, 175);
    ctx.font = "bold 46px sans-serif";
    ctx.fillText("Z", 360, 145);
  } else if (slot === "evening") {
    // Sunset gradient + soft horizon + glowing star
    const grad = ctx.createLinearGradient(0, 0, 0, IMG_SIZE);
    grad.addColorStop(0, "#311b92");
    grad.addColorStop(0.55, slotState.evening.bg);
    grad.addColorStop(1, "#ff7043");
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, IMG_SIZE, IMG_SIZE);

    // Setting sun
    ctx.fillStyle = "#ffca28";
    ctx.beginPath();
    ctx.arc(cx, 315, 95, Math.PI, 0);
    ctx.fill();

    // Horizon hill
    ctx.fillStyle = "#1a102b";
    ctx.beginPath();
    ctx.ellipse(cx, 395, 280, 100, 0, 0, Math.PI * 2);
    ctx.fill();

    // Small stars
    ctx.fillStyle = "#fff9c4";
    for (const [x, y, r] of [
      [150, 130, 5],
      [240, 95, 7],
      [330, 140, 5],
      [195, 170, 4],
      [300, 190, 4],
    ]) {
      ctx.beginPath();
      ctx.arc(x, y, r, 0, Math.PI * 2);
      ctx.fill();
    }
  } else if (slot === "night") {
    // Deep starry night + crescent moon
    ctx.fillStyle = slotState.night.bg;
    ctx.fillRect(0, 0, IMG_SIZE, IMG_SIZE);

    // Stars
    ctx.fillStyle = "#fef08a";
    for (const [x, y, r] of [
      [120, 140, 4],
      [165, 95, 5],
      [310, 110, 6],
      [365, 175, 4],
      [130, 320, 4],
      [350, 330, 5],
      [250, 380, 4],
      [295, 290, 3],
    ]) {
      ctx.beginPath();
      ctx.arc(x, y, r, 0, Math.PI * 2);
      ctx.fill();
    }

    // Crescent moon
    ctx.fillStyle = "#fde047";
    ctx.beginPath();
    ctx.arc(225, 235, 95, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = slotState.night.bg;
    ctx.beginPath();
    ctx.arc(265, 210, 82, 0, Math.PI * 2);
    ctx.fill();
  }

  ctx.restore();
}

function renderSlot(slot) {
  const canvas = document.getElementById(`canvas-${slot}`);
  const ctx = canvas.getContext("2d");
  const state = slotState[slot];

  if (!state.img) {
    drawDefaultSlot(slot, ctx);
    return;
  }

  ctx.save();
  ctx.fillStyle = state.bg;
  ctx.fillRect(0, 0, IMG_SIZE, IMG_SIZE);

  // Fit-cover by default, scaled by user zoom
  const baseScale = Math.max(IMG_SIZE / state.img.width, IMG_SIZE / state.img.height);
  const scale = baseScale * state.zoom;
  const drawW = state.img.width * scale;
  const drawH = state.img.height * scale;
  const dx = (IMG_SIZE - drawW) / 2;
  const dy = (IMG_SIZE - drawH) / 2;

  ctx.drawImage(state.img, dx, dy, drawW, drawH);
  ctx.restore();
}

function loadImageFile(slot, file) {
  if (!file || !file.type.startsWith("image/")) return;
  const reader = new FileReader();
  reader.onload = (ev) => {
    const img = new Image();
    img.onload = () => {
      slotState[slot].img = img;
      slotState[slot].zoom = 1;
      document.querySelector(`[data-slot-zoom="${slot}"]`).value = "1";
      renderSlot(slot);
    };
    img.src = ev.target.result;
  };
  reader.readAsDataURL(file);
}

// =========================================================================
// Binary Packing: Config JSON + 4x RGB565 Images -> clockdata.bin
// =========================================================================
function clampInt(val, min, max, fallback) {
  const n = parseInt(val, 10);
  if (!Number.isFinite(n)) return fallback;
  return Math.min(max, Math.max(min, n));
}

function readConfigFromForm() {
  return {
    wifi: {
      ssid: document.getElementById("cfg-wifi-ssid").value.trim(),
      password: document.getElementById("cfg-wifi-pass").value,
    },
    mqtt: {
      enabled: document.getElementById("cfg-mqtt-enabled").checked,
      server: document.getElementById("cfg-mqtt-server").value.trim(),
      port: clampInt(document.getElementById("cfg-mqtt-port").value, 1, 65535, 1883),
      user: document.getElementById("cfg-mqtt-user").value.trim(),
      password: document.getElementById("cfg-mqtt-pass").value,
      topic: document.getElementById("cfg-mqtt-topic").value.trim() || "sleepclock/set",
    },
    manual: {
      default_active: document.getElementById("cfg-manual-default").checked,
      allow_toggle: document.getElementById("cfg-allow-toggle").checked,
    },
    modes: {
      nap_enabled: document.getElementById("cfg-nap-enabled").checked,
      evening_enabled: document.getElementById("cfg-evening-enabled").checked,
    },
    durations: {
      day_min: clampInt(document.getElementById("cfg-dur-day").value, 0, 1440, 120),
      nap_min: clampInt(document.getElementById("cfg-dur-nap").value, 0, 1440, 120),
      evening_min: clampInt(document.getElementById("cfg-dur-evening").value, 0, 1440, 30),
      night_min: clampInt(document.getElementById("cfg-dur-night").value, 0, 1440, 660),
    },
    transitions: {
      day: document.getElementById("cfg-next-day").value || "off",
      nap: document.getElementById("cfg-next-nap").value || "off",
      evening: document.getElementById("cfg-next-evening").value || "night",
      night: document.getElementById("cfg-next-night").value || "day",
    },
    brightness: {
      day: clampInt(document.getElementById("cfg-bri-day").value, 1, 100, 15),
      nap: clampInt(document.getElementById("cfg-bri-nap").value, 1, 100, 5),
      evening: clampInt(document.getElementById("cfg-bri-evening").value, 1, 100, 15),
      night: clampInt(document.getElementById("cfg-bri-night").value, 1, 100, 5),
    },
  };
}

function validateConfig(cfg) {
  if (cfg.mqtt.enabled) {
    if (!cfg.wifi.ssid) {
      throw new Error("Wi-Fi SSID is required when Wi-Fi & MQTT mode is enabled.");
    }
    if (!cfg.mqtt.server) {
      throw new Error("MQTT Broker address is required when Wi-Fi & MQTT mode is enabled.");
    }
  }
}

function applyConfigToForm(cfg) {
  if (!cfg || typeof cfg !== "object") return;
  if (cfg.wifi) {
    document.getElementById("cfg-wifi-ssid").value = cfg.wifi.ssid || "";
    document.getElementById("cfg-wifi-pass").value = cfg.wifi.password || "";
  }
  if (cfg.mqtt) {
    document.getElementById("cfg-mqtt-enabled").checked = Boolean(cfg.mqtt.enabled);
    document.getElementById("cfg-mqtt-server").value = cfg.mqtt.server || "";
    document.getElementById("cfg-mqtt-port").value = cfg.mqtt.port ?? 1883;
    document.getElementById("cfg-mqtt-user").value = cfg.mqtt.user || "";
    document.getElementById("cfg-mqtt-pass").value = cfg.mqtt.password || "";
    document.getElementById("cfg-mqtt-topic").value = cfg.mqtt.topic || "sleepclock/set";
    toggleMqttFields();
  }
  if (cfg.manual) {
    document.getElementById("cfg-manual-default").checked = cfg.manual.default_active ?? true;
    document.getElementById("cfg-allow-toggle").checked = cfg.manual.allow_toggle ?? true;
  }
  if (cfg.modes) {
    document.getElementById("cfg-nap-enabled").checked = cfg.modes.nap_enabled ?? true;
    document.getElementById("cfg-evening-enabled").checked = cfg.modes.evening_enabled ?? true;
    updateOptionalModesUI();
  }
  if (cfg.durations) {
    document.getElementById("cfg-dur-day").value = cfg.durations.day_min ?? 120;
    document.getElementById("cfg-dur-nap").value = cfg.durations.nap_min ?? 120;
    document.getElementById("cfg-dur-evening").value = cfg.durations.evening_min ?? 30;
    document.getElementById("cfg-dur-night").value = cfg.durations.night_min ?? 660;
  }
  if (cfg.transitions) {
    const setSelect = (id, val) => {
      const el = document.getElementById(id);
      if (val && [...el.options].some((o) => o.value === val)) {
        el.value = val;
      }
    };
    setSelect("cfg-next-day", cfg.transitions.day);
    setSelect("cfg-next-nap", cfg.transitions.nap);
    setSelect("cfg-next-evening", cfg.transitions.evening);
    setSelect("cfg-next-night", cfg.transitions.night);
  }
  if (cfg.brightness) {
    document.getElementById("cfg-bri-day").value = cfg.brightness.day ?? 15;
    document.getElementById("cfg-bri-nap").value = cfg.brightness.nap ?? 5;
    document.getElementById("cfg-bri-evening").value = cfg.brightness.evening ?? 15;
    document.getElementById("cfg-bri-night").value = cfg.brightness.night ?? 5;
  }
}

function canvasToRgb565(canvas) {
  const ctx = canvas.getContext("2d");
  const { data } = ctx.getImageData(0, 0, IMG_SIZE, IMG_SIZE);
  const out = new Uint8Array(IMG_BYTES);
  let j = 0;
  for (let i = 0; i < data.length; i += 4) {
    const r = data[i];
    const g = data[i + 1];
    const b = data[i + 2];
    const rgb565 = ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
    // Little-endian (matches LV_COLOR_DEPTH=16, LV_COLOR_16_SWAP=0)
    out[j++] = rgb565 & 0xff;
    out[j++] = (rgb565 >> 8) & 0xff;
  }
  return out;
}

function buildClockDataPartition() {
  const cfg = readConfigFromForm();
  validateConfig(cfg);
  const jsonBytes = new TextEncoder().encode(JSON.stringify(cfg));
  if (jsonBytes.length > 4080) {
    throw new Error("Configuration JSON is too large (> 4080 bytes).");
  }

  const buf = new Uint8Array(CLOCKDATA_TOTAL_SIZE);
  buf.fill(0xff); // Flash erased state

  const view = new DataView(buf.buffer);
  let imgMask = 0;
  for (let i = 0; i < SLOTS.length; i++) {
    const slot = SLOTS[i];
    if (slot === "nap" && !cfg.modes.nap_enabled) continue;
    if (slot === "evening" && !cfg.modes.evening_enabled) continue;
    imgMask |= 1 << i;
    const canvas = document.getElementById(`canvas-${slot}`);
    const rgb = canvasToRgb565(canvas);
    buf.set(rgb, SLOT_OFFSETS[slot]);
  }

  // Header: "SCLK" + version(1) + json_len + img_mask
  buf[0] = 0x53; // 'S'
  buf[1] = 0x43; // 'C'
  buf[2] = 0x4c; // 'L'
  buf[3] = 0x4b; // 'K'
  view.setUint32(4, 1, true);
  view.setUint32(8, jsonBytes.length, true);
  view.setUint32(12, imgMask, true);
  buf.set(jsonBytes, 16);

  return buf;
}

function uint8ToBinaryString(u8) {
  const CHUNK = 0x8000;
  let str = "";
  for (let i = 0; i < u8.length; i += CHUNK) {
    str += String.fromCharCode.apply(null, u8.subarray(i, i + CHUNK));
  }
  return str;
}

// =========================================================================
// Web Serial Flashing via esptool-js
// =========================================================================
async function checkFirmwareAvailability() {
  try {
    const res = await fetch("./firmware/firmware.bin", { method: "HEAD", cache: "no-store" });
    firmwareAvailable = res.ok;
  } catch {
    firmwareAvailable = false;
  }

  if (firmwareAvailable) {
    firmwareStatusEl.textContent = "Firmware ready ✓";
    firmwareStatusEl.className = "pill pill-ok";
  } else {
    firmwareStatusEl.textContent = "Firmware not built yet (Config/Images mode ready)";
    firmwareStatusEl.className = "pill pill-muted";
  }
  setBusy(false);
}

// mode: "full" | "data" | "images"
async function flashDevice(mode) {
  if (!("serial" in navigator)) {
    alert("Web Serial API is not supported by this browser. Please use Chrome, Edge, or Brave.");
    return;
  }

  setBusy(true);
  clearLog(
    mode === "images"
      ? "Converting active images to RGB565 (keeping existing device config untouched)..."
      : "Building data partition (config JSON + active RGB565 images)..."
  );
  setProgress("Building data...", 5);

  let port = null;
  let transport = null;

  try {
    const fileArray = [];

    if (mode === "full") {
      setProgress("Fetching firmware binaries...", 12);
      for (const fw of FIRMWARE_FILES) {
        const res = await fetch(fw.url, { cache: "no-store" });
        if (!res.ok) {
          throw new Error(`Missing file: ${fw.url}. Please build the firmware first (see README).`);
        }
        const ab = await res.arrayBuffer();
        fileArray.push({
          data: uint8ToBinaryString(new Uint8Array(ab)),
          address: fw.address,
        });
        appendLog(`Loaded ${fw.url} -> 0x${fw.address.toString(16)}`);
      }
    }

    if (mode === "images") {
      const napEnabled = document.getElementById("cfg-nap-enabled").checked;
      const eveningEnabled = document.getElementById("cfg-evening-enabled").checked;
      const activeSlots = SLOTS.filter((slot) => {
        if (slot === "nap" && !napEnabled) return false;
        if (slot === "evening" && !eveningEnabled) return false;
        return true;
      });
      const customSlots = activeSlots.filter((slot) => slotState[slot].img !== null);

      let slotsToFlash = customSlots;
      if (customSlots.length === 0) {
        const ok = confirm(
          "You have not selected any custom image in this session.\nDo you want to overwrite your clock's active images with the built-in default illustrations?"
        );
        if (!ok) {
          setBusy(false);
          clearLog("Cancelled.");
          progressWrap.classList.add("hidden");
          return;
        }
        slotsToFlash = activeSlots;
      }

      for (const slot of slotsToFlash) {
        const canvas = document.getElementById(`canvas-${slot}`);
        const rgb = canvasToRgb565(canvas);
        const addr = CLOCKDATA_OFFSET + SLOT_OFFSETS[slot];
        fileArray.push({
          data: uint8ToBinaryString(rgb),
          address: addr,
        });
        appendLog(`Prepared image '${slot}' (${(rgb.length / 1024).toFixed(0)} KB) -> 0x${addr.toString(16)}`);
      }
      appendLog("Unmodified image slots and config sector (0x310000) will NOT be touched.");
    } else {
      const clockDataBytes = buildClockDataPartition();
      appendLog(`clockdata partition built (${(clockDataBytes.length / 1024).toFixed(0)} KB).`);
      fileArray.push({
        data: uint8ToBinaryString(clockDataBytes),
        address: CLOCKDATA_OFFSET,
      });
    }

    setProgress("Select USB serial port...", 20);
    port = await navigator.serial.requestPort();
    transport = new Transport(port, true);

    const terminal = {
      clean() {},
      writeLine(data) {
        appendLog(data);
      },
      write(data) {
        if (data && data.trim()) appendLog(data.trim());
      },
    };

    const loader = new ESPLoader({
      transport,
      baudrate: 921600,
      terminal,
    });

    setProgress("Connecting to ESP32-S3...", 25);
    const chip = await loader.main();
    appendLog(`Detected chip: ${chip}`);

    setProgress("Writing to Flash...", 30);
    const totalFiles = fileArray.length;

    await loader.writeFlash({
      fileArray,
      flashSize: "keep",
      flashMode: "keep",
      flashFreq: "keep",
      eraseAll: false,
      compress: true,
      reportProgress(fileIndex, written, total) {
        const fileFraction = written / total;
        const overall = 30 + ((fileIndex + fileFraction) / totalFiles) * 68;
        setProgress(`Flashing (${fileIndex + 1}/${totalFiles})...`, overall);
      },
    });

    setProgress("Restarting ESP32...", 99);
    await loader.hardReset();
    setProgress("Done! Your clock is restarting.", 100);
    appendLog("✅ Flashing completed successfully!");
  } catch (err) {
    appendLog(`❌ Error: ${err.message || err}`);
    setProgress("Flashing failed", 0);
  } finally {
    try {
      if (transport) await transport.disconnect();
    } catch {
      // ignore disconnect errors
    }
    setBusy(false);
  }
}

// =========================================================================
// Event Wiring
// =========================================================================
let mqttToggledOnce = false;
function toggleMqttFields(fromUserClick = false) {
  const enabled = document.getElementById("cfg-mqtt-enabled").checked;
  document.getElementById("mqtt-fields").classList.toggle("hidden", !enabled);
  if (fromUserClick && enabled && !mqttToggledOnce) {
    mqttToggledOnce = true;
    document.getElementById("cfg-manual-default").checked = false;
  }
}

const DEFAULT_TRANSITIONS = {
  day: "off",
  nap: "off",
  evening: "night",
  night: "day",
};

const TARGET_LABELS = {
  off: "⏻ Off",
  day: "☀️ Day",
  nap: "☁️ Nap",
  evening: "🌇 Evening",
  night: "🌙 Night",
};

function updateOptionalModesUI() {
  const napEnabled = document.getElementById("cfg-nap-enabled").checked;
  const eveningEnabled = document.getElementById("cfg-evening-enabled").checked;

  const setSlotVisibility = (slot, enabled) => {
    document.querySelector(`.image-slot[data-slot="${slot}"]`).classList.toggle("slot-disabled", !enabled);
    document.querySelector(`[data-mode-row="${slot}"]`).classList.toggle("hidden", !enabled);
  };

  setSlotVisibility("nap", napEnabled);
  setSlotVisibility("evening", eveningEnabled);

  // Build allowed transition targets (only active modes + Off)
  const availableTargets = ["off", "day"];
  if (napEnabled) availableTargets.push("nap");
  if (eveningEnabled) availableTargets.push("evening");
  availableTargets.push("night");

  for (const slot of SLOTS) {
    const select = document.getElementById(`cfg-next-${slot}`);
    const previous = select.value || DEFAULT_TRANSITIONS[slot];
    const choices = availableTargets.filter((t) => t !== slot);

    select.innerHTML = "";
    for (const target of choices) {
      const opt = document.createElement("option");
      opt.value = target;
      opt.textContent = TARGET_LABELS[target];
      select.appendChild(opt);
    }

    if (choices.includes(previous)) {
      select.value = previous;
    } else if (choices.includes(DEFAULT_TRANSITIONS[slot])) {
      select.value = DEFAULT_TRANSITIONS[slot];
    } else {
      select.value = "off";
    }
  }

  const steps = ["Day"];
  if (napEnabled) steps.push("Nap");
  if (eveningEnabled) steps.push("Evening");
  steps.push("Night", "Off");
  document.getElementById("cycle-preview").textContent = steps.join(" → ");
}

function init() {
  if (!("serial" in navigator)) {
    document.getElementById("serial-warning").classList.remove("hidden");
  }

  // Render default illustrations & wire drag/drop + controls
  for (const slot of SLOTS) {
    renderSlot(slot);

    const card = document.querySelector(`.image-slot[data-slot="${slot}"]`);
    const fileInput = document.querySelector(`[data-slot-input="${slot}"]`);
    const zoomInput = document.querySelector(`[data-slot-zoom="${slot}"]`);
    const bgInput = document.querySelector(`[data-slot-bg="${slot}"]`);

    fileInput.addEventListener("change", (e) => {
      loadImageFile(slot, e.target.files[0]);
      e.target.value = "";
    });

    zoomInput.addEventListener("input", (e) => {
      slotState[slot].zoom = parseFloat(e.target.value);
      renderSlot(slot);
    });

    bgInput.addEventListener("input", (e) => {
      slotState[slot].bg = e.target.value;
      renderSlot(slot);
    });

    card.addEventListener("dragover", (e) => {
      e.preventDefault();
      card.classList.add("dragover");
    });
    card.addEventListener("dragleave", () => card.classList.remove("dragover"));
    card.addEventListener("drop", (e) => {
      e.preventDefault();
      card.classList.remove("dragover");
      loadImageFile(slot, e.dataTransfer.files[0]);
    });
  }

  document.getElementById("btn-reset-images").addEventListener("click", () => {
    for (const slot of SLOTS) {
      slotState[slot].img = null;
      slotState[slot].zoom = 1;
      document.querySelector(`[data-slot-zoom="${slot}"]`).value = "1";
      renderSlot(slot);
    }
  });

  document.getElementById("cfg-mqtt-enabled").addEventListener("change", () => toggleMqttFields(true));
  document.getElementById("cfg-nap-enabled").addEventListener("change", updateOptionalModesUI);
  document.getElementById("cfg-evening-enabled").addEventListener("change", updateOptionalModesUI);
  updateOptionalModesUI();

  // Export / Import config JSON
  document.getElementById("btn-export-cfg").addEventListener("click", () => {
    const cfg = readConfigFromForm();
    const blob = new Blob([JSON.stringify(cfg, null, 2)], { type: "application/json" });
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = "sleepclock-config.json";
    a.click();
    URL.revokeObjectURL(a.href);
  });

  document.getElementById("input-import-cfg").addEventListener("change", (e) => {
    const file = e.target.files[0];
    e.target.value = "";
    if (!file) return;
    const reader = new FileReader();
    reader.onload = (ev) => {
      try {
        applyConfigToForm(JSON.parse(ev.target.result));
        appendLog("JSON configuration imported.");
      } catch {
        alert("Invalid JSON file.");
      }
    };
    reader.readAsText(file);
  });

  // Download clockdata.bin
  btnDownloadData.addEventListener("click", () => {
    try {
      const bin = buildClockDataPartition();
      const blob = new Blob([bin], { type: "application/octet-stream" });
      const a = document.createElement("a");
      a.href = URL.createObjectURL(blob);
      a.download = "clockdata.bin";
      a.click();
      URL.revokeObjectURL(a.href);
      appendLog("Downloaded clockdata.bin (flash offset: 0x310000).");
    } catch (err) {
      alert(err.message);
    }
  });

  btnFlashFull.addEventListener("click", () => flashDevice("full"));
  btnFlashData.addEventListener("click", () => flashDevice("data"));
  btnFlashImages.addEventListener("click", () => flashDevice("images"));

  checkFirmwareAvailability();
}

init();
