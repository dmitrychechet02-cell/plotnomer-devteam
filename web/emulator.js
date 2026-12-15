// Веб-эмулятор плотномера: загружает C-ядро (WebAssembly) и рисует «RAM дисплея» на canvas.
// Логики прибора здесь нет — всё в src/, здесь только ввод/вывод и панель имитации.

const WIDTH = 128;
const HEIGHT = 64;
const SCALE = 5;
const TICK_MS = 100;
const JOURNAL_PAGE_SIZE = 10;

// Порядок совпадает с btn_id_t (src/input/buttons.h).
const BUTTONS = {
  power: 0,
  up: 1,
  down: 2,
  left: 3,
  right: 4,
  ok: 5,
  back: 6,
  charge: 7,
};
// Порядок совпадает с app_screen_id_t (src/app/app.h).
const SCREENS = [
  "home",
  "menu",
  "journal-view",
  "journal-state",
  "calib",
  "calib-data",
  "diag",
  "about",
  "confirm",
  "battery",
  "datetime",
  "off",
];
const COLORS = {
  white: [235, 244, 255],
  blue: [80, 190, 255],
  yellow: [255, 214, 64],
  green: [120, 255, 150],
};
const SOURCE_CSV = ["INTERVAL", "ALARM", "ERROR", "MANUAL"];
const SOURCE_PREVIEW = ["инт.", "тревога", "ошибка", "вручную"];
const SOUND_PATTERNS = {
  0: [{ at: 0, duration: 0.06, frequency: 2000 }], // подтверждение
  1: [
    { at: 0, duration: 0.08, frequency: 1500 },
    { at: 0.16, duration: 0.08, frequency: 1500 },
  ], // ошибка
  2: [
    { at: 0, duration: 0.12, frequency: 2400 },
    { at: 0.18, duration: 0.12, frequency: 2400 },
    { at: 0.36, duration: 0.18, frequency: 2400 },
  ], // авария
};
const KEYBOARD = {
  ArrowUp: "up",
  ArrowDown: "down",
  ArrowLeft: "left",
  ArrowRight: "right",
  Enter: "ok",
  Escape: "back",
  Backspace: "back",
  " ": "ok",
  p: "power",
  P: "power",
  c: "charge",
  C: "charge",
  з: "charge",
  З: "charge",
};

const canvas = document.getElementById("screen");
const ctx = canvas.getContext("2d");
const colorSelect = document.getElementById("color");
const errorBox = document.getElementById("error");
const simDensity = document.getElementById("sim-density");
const simDensityRange = document.getElementById("sim-density-range");
const simTemp = document.getElementById("sim-temp");
const simTempRange = document.getElementById("sim-temp-range");
const simFault = document.getElementById("sim-fault");
const simLink = document.getElementById("sim-link");
const simError = document.getElementById("sim-error");
const simBattery = document.getElementById("sim-battery");
const simBatteryRange = document.getElementById("sim-battery-range");
const simPoll = document.querySelector('[data-testid="sim-poll"]');
const timeSync = document.querySelector('[data-testid="time-sync"]');
const journalDownload = document.querySelector('[data-testid="journal-download"]');
const journalFilterSelect = document.querySelector('[data-testid="journal-filter"]');
const journalPrev = document.querySelector('[data-testid="journal-prev"]');
const journalNext = document.querySelector('[data-testid="journal-next"]');
const journalPageLabel = document.querySelector('[data-testid="journal-page"]');
const audioMute = document.getElementById("audio-mute");
const out = {
  title: document.querySelector('[data-testid="state-title"]'),
  density: document.querySelector('[data-testid="state-density"]'),
  temp: document.querySelector('[data-testid="state-temp"]'),
  link: document.querySelector('[data-testid="state-link"]'),
  status: document.querySelector('[data-testid="state-status"]'),
  battery: document.querySelector('[data-testid="state-battery"]'),
  journal: document.querySelector('[data-testid="state-journal"]'),
  time: document.querySelector('[data-testid="state-time"]'),
  sensor: document.querySelector('[data-testid="state-sensor"]'),
  power: document.querySelector('[data-testid="state-power"]'),
  measured: document.querySelector('[data-testid="sim-measured"]'),
  journalSummary: document.querySelector('[data-testid="journal-summary"]'),
  journalPreview: document.querySelector('[data-testid="journal-preview"]'),
};

let wasm = null;
let color = COLORS.white;
let paused = false;
let lastBeepSeq = 0;
let audioCtx = null;
let audioMuted = false;
let journalFilter = "";
let journalPage = 0;
const journalScan = { key: null, entries: [] };

function readCString(ptr) {
  const mem = new Uint8Array(wasm.memory.buffer);
  let end = ptr;
  while (mem[end] !== 0) end++;
  return new TextDecoder().decode(mem.subarray(ptr, end));
}

function displayRam() {
  return new Uint8Array(wasm.memory.buffer, wasm.emu_display_ram(), (WIDTH * HEIGHT) / 8);
}

function pixel(x, y) {
  const ram = displayRam();
  return (ram[(y >> 3) * WIDTH + x] >> (y & 7)) & 1;
}

const u32 = (value) => value >>> 0;
const p2 = (value) => String(value).padStart(2, "0");
const fmt = (value, digits) => Number(value).toFixed(digits);

function formatEpoch(epoch) {
  // Ядро хранит местное время прибора как секунды «как UTC» — читаем теми же UTC-полями.
  const d = new Date(epoch * 1000);
  return `${p2(d.getUTCDate())}.${p2(d.getUTCMonth() + 1)}.${d.getUTCFullYear()} ${p2(
    d.getUTCHours(),
  )}:${p2(d.getUTCMinutes())}:${p2(d.getUTCSeconds())}`;
}

function formatShort(epoch) {
  const d = new Date(epoch * 1000);
  return `${p2(d.getUTCDate())}.${p2(d.getUTCMonth() + 1)} ${p2(d.getUTCHours())}:${p2(
    d.getUTCMinutes(),
  )}`;
}

function readEntry(index) {
  const ptr = wasm.emu_journal_entry(index);
  if (!ptr) return null;
  const view = new DataView(wasm.memory.buffer, ptr, 32);
  return {
    seq: view.getUint32(4, true),
    timestamp: view.getUint32(8, true),
    densityMkg: view.getInt32(12, true),
    tempC100: view.getInt16(16, true),
    status: view.getUint16(18, true),
    quality: view.getUint8(20),
    src: view.getUint8(21),
  };
}

function state() {
  return {
    title: readCString(wasm.emu_title()),
    screen: SCREENS[wasm.emu_screen_id()] ?? "unknown",
    on: wasm.emu_is_on() === 1,
    screenOn: wasm.emu_screen_on() === 1,
    powered: wasm.emu_powered() === 1,
    depth: wasm.emu_menu_depth(),
    selected: wasm.emu_selected(),
    editing: wasm.emu_editing() === 1,
    contrast: wasm.emu_contrast(),
    inverted: wasm.emu_inverted() === 1,
    brightness: wasm.emu_brightness(),
    lang: wasm.emu_lang() === 0 ? "ru" : "en",
    densityMkg: wasm.emu_density_mkg_m3(),
    density: wasm.emu_density_mkg_m3() / 1000,
    densityText: readCString(wasm.emu_density_text()),
    densityUnit: wasm.emu_density_unit(),
    densityUnitText: readCString(wasm.emu_density_unit_text()),
    tempC100: wasm.emu_temp_c100(),
    temp: wasm.emu_temp_c100() / 100,
    statusBits: u32(wasm.emu_status()),
    raw: u32(wasm.emu_raw()),
    quality: wasm.emu_quality(),
    linkOk: wasm.emu_link_ok() === 1,
    measValid: wasm.emu_meas_valid() === 1,
    haveMeas: wasm.emu_have_meas() === 1,
    failCycles: wasm.emu_fail_cycles(),
    errorCode: wasm.emu_error_code(),
    okCount: u32(wasm.emu_ok_count()),
    crcErrCount: u32(wasm.emu_crc_err_count()),
    timeoutCount: u32(wasm.emu_timeout_count()),
    frameErrCount: u32(wasm.emu_frame_err_count()),
    errorCount: u32(wasm.emu_error_count()),
    batteryMv: wasm.emu_battery_mv(),
    batteryPct: wasm.emu_battery_percent(),
    alarm: wasm.emu_alarm_active() === 1,
    recording: wasm.emu_recording() === 1,
    sensorAddr: wasm.emu_sensor_addr(),
    sensorAddrNew: wasm.emu_sensor_addr_new(),
    sensorBaud: wasm.emu_sensor_baud(),
    sensorBaudNew: wasm.emu_sensor_baud_new(),
    baudRate: u32(wasm.emu_baud_rate()),
    pollMs: u32(wasm.emu_poll_ms()),
    logMs: u32(wasm.emu_log_ms()),
    timeoutMs: u32(wasm.emu_screen_timeout_ms()),
    alarmLow: wasm.emu_alarm_low(),
    alarmHigh: wasm.emu_alarm_high(),
    alarmEnabled: wasm.emu_alarm_enabled() === 1,
    calMedium: wasm.emu_cal_medium(),
    calRefD10: wasm.emu_cal_ref_d10(),
    calZero: wasm.emu_cal_zero_mkg_m3(),
    calSpan: wasm.emu_cal_span_x1000(),
    calCfgValid: wasm.emu_cal_cfg_valid() === 1,
    infoValid: wasm.emu_info_valid() === 1,
    serial: readCString(wasm.emu_sensor_serial()),
    fw: u32(wasm.emu_sensor_fw()),
    hw: u32(wasm.emu_sensor_hw()),
    time: u32(wasm.emu_clock_epoch()),
    journalCount: u32(wasm.emu_journal_count()),
    journalCapacity: u32(wasm.emu_journal_capacity()),
    simDensityMkg: wasm.emu_sim_density(),
    simDensity: wasm.emu_sim_density() / 1000,
    simTempC100: wasm.emu_sim_temp(),
    simTemp: wasm.emu_sim_temp() / 100,
    simFault: wasm.emu_sim_fault(),
    simLinkFault: wasm.emu_sim_link_fault(),
    simDataError: wasm.emu_sim_data_error() === 1,
    simBatteryMv: wasm.emu_sim_battery_mv(),
    simMeasuredMkg: wasm.emu_sim_measured_mkg(),
    beepSeq: u32(wasm.emu_beep_seq()),
    beepPattern: u32(wasm.emu_beep_pattern()),
    warningText: readCString(wasm.emu_warning_text()),
    statusText: readCString(wasm.emu_status_text()),
    flushes: u32(wasm.emu_flush_count()),
  };
}

function screenName(s) {
  if (!s.on) return "—";
  if (!s.screenOn) return "экран погашен";
  if (s.screen === "home") return "Главный экран";
  return s.title;
}

function ensureAudio() {
  if (audioCtx) {
    if (audioCtx.state === "suspended") audioCtx.resume().catch(() => {});
    return;
  }
  try {
    const Ctor = window.AudioContext || window.webkitAudioContext;
    if (Ctor) audioCtx = new Ctor();
  } catch {
    audioCtx = null;
  }
}

function playBeep(pattern) {
  if (audioMuted || !audioCtx || audioCtx.state !== "running") return;
  const now = audioCtx.currentTime;
  for (const beep of SOUND_PATTERNS[pattern] ?? []) {
    const osc = audioCtx.createOscillator();
    const gain = audioCtx.createGain();
    osc.type = "square";
    osc.frequency.value = beep.frequency;
    gain.gain.setValueAtTime(0.0001, now + beep.at);
    gain.gain.exponentialRampToValueAtTime(0.12, now + beep.at + 0.01);
    gain.gain.exponentialRampToValueAtTime(0.0001, now + beep.at + beep.duration);
    osc.connect(gain).connect(audioCtx.destination);
    osc.start(now + beep.at);
    osc.stop(now + beep.at + beep.duration + 0.02);
  }
}

function detectBeep(s) {
  if (s.beepSeq === lastBeepSeq) return;
  lastBeepSeq = s.beepSeq;
  playBeep(s.beepPattern);
}

/** Записи журнала по возрастанию seq с учётом фильтра; кэш по фильтру, числу и новому seq. */
function journalEntries(count, newestSeq) {
  const key = `${journalFilter}:${count}:${newestSeq}`;
  if (journalScan.key === key) return journalScan.entries;
  const entries = [];
  for (let i = 0; i < count; i++) {
    const e = readEntry(i);
    if (!e) continue;
    if (journalFilter !== "" && String(e.src) !== journalFilter) continue;
    entries.push(e);
  }
  journalScan.key = key;
  journalScan.entries = entries;
  return entries;
}

function journalCell(text) {
  const td = document.createElement("td");
  td.textContent = text;
  return td;
}

function journalEmptyRow(text) {
  const tr = document.createElement("tr");
  const td = journalCell(text);
  td.colSpan = 4;
  tr.append(td);
  return tr;
}

function updateJournalPreview(s) {
  const newest = s.journalCount > 0 ? readEntry(s.journalCount - 1) : null;
  const entries = journalEntries(s.journalCount, newest ? newest.seq : 0);
  const filtered = journalFilter !== "";
  out.journalSummary.textContent = filtered
    ? `${entries.length} из ${s.journalCount}`
    : `${s.journalCount} / ${s.journalCapacity}`;

  const pages = Math.max(1, Math.ceil(entries.length / JOURNAL_PAGE_SIZE));
  if (journalPage > pages - 1) journalPage = pages - 1;
  if (journalPage < 0) journalPage = 0;
  journalPageLabel.textContent = `Стр. ${journalPage + 1} из ${pages}`;
  journalPrev.disabled = entries.length === 0 || journalPage <= 0;
  journalNext.disabled = entries.length === 0 || journalPage >= pages - 1;

  const body = out.journalPreview;
  body.replaceChildren();
  if (s.journalCount === 0) {
    body.append(journalEmptyRow("Журнал пуст"));
    return;
  }
  if (entries.length === 0) {
    body.append(journalEmptyRow("Нет записей по фильтру"));
    return;
  }
  const first = entries.length - 1 - journalPage * JOURNAL_PAGE_SIZE;
  const last = Math.max(0, first - JOURNAL_PAGE_SIZE + 1);
  for (let i = first; i >= last; i--) {
    const e = entries[i];
    const tr = document.createElement("tr");
    const cells = [
      formatShort(e.timestamp),
      e.status & 1 ? readCString(wasm.emu_format_density(e.densityMkg, 2)) : "—",
      fmt(e.tempC100 / 100, 1),
      SOURCE_PREVIEW[e.src] ?? "—",
    ];
    for (const text of cells) {
      tr.append(journalCell(text));
    }
    body.append(tr);
  }
}

function draw() {
  const s = state();
  ctx.fillStyle = "#050607";
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  if (s.powered) {
    const alpha = 0.3 + (0.7 * s.contrast) / 255;
    const [r, g, b] = color;
    ctx.fillStyle = `rgba(${r}, ${g}, ${b}, ${alpha.toFixed(3)})`;
    const ram = displayRam();
    for (let y = 0; y < HEIGHT; y++) {
      for (let x = 0; x < WIDTH; x++) {
        let on = (ram[(y >> 3) * WIDTH + x] >> (y & 7)) & 1;
        if (s.inverted) on ^= 1;
        if (on) ctx.fillRect(x * SCALE, y * SCALE, SCALE - 1, SCALE - 1);
      }
    }
  }

  out.title.textContent = screenName(s);
  out.density.textContent = s.measValid ? `${s.densityText} ${s.densityUnitText}` : "—";
  out.temp.textContent = s.measValid ? `${fmt(s.temp, 2)} °C` : "—";
  const linkParts = [s.linkOk ? "OK" : "нет связи"];
  if (s.failCycles > 0) linkParts.push(`сбоев ${s.failCycles}/3`);
  if (s.errorCode) linkParts.push(`ошибка 0x${Number(s.errorCode).toString(16)}`);
  out.link.textContent = linkParts.join(", ");
  const statusParts = [];
  if (s.alarm) statusParts.push("АВАРИЯ");
  if (s.warningText) statusParts.push(s.warningText);
  if (statusParts.length === 0) statusParts.push(s.statusText);
  out.status.textContent = statusParts.join("; ");
  out.battery.textContent = `${fmt(s.batteryMv / 1000, 2)} В · ${s.batteryPct} %`;
  out.journal.textContent = `${s.journalCount} / ${s.journalCapacity}${
    s.recording ? ", запись включена" : ", запись выключена"
  }`;
  out.time.textContent = formatEpoch(s.time);
  out.sensor.textContent = `адрес ${s.sensorAddr}, ${s.baudRate} бит/с${
    s.infoValid && s.serial ? `, ${s.serial}` : ""
  }`;
  out.power.textContent = s.on ? (s.screenOn ? "включён" : "включён, экран погашен") : "выключен";
  out.measured.textContent = `${fmt(s.simMeasuredMkg / 1000, 3)} кг/м³`;
  updateJournalPreview(s);
  detectBeep(s);
}

// ---------- кнопки ----------

function button(name, down) {
  const code = BUTTONS[name];
  if (code === undefined) throw new Error(`Неизвестная кнопка: ${name}`);
  wasm.emu_button(code, down ? 1 : 0);
  document.querySelector(`[data-key="${name}"]`)?.classList.toggle("pressed", down);
  draw();
}

/** Короткое нажатие. */
function press(name) {
  button(name, true);
  button(name, false);
}

function tick(ms) {
  for (let left = ms; left > 0; left -= TICK_MS) {
    wasm.emu_tick(Math.min(left, TICK_MS));
  }
  draw();
}

/** Удержание кнопки ms миллисекунд (для тестов и консоли; в режиме ?paused=1). */
function hold(name, ms) {
  button(name, true);
  tick(ms);
  button(name, false);
}

// ---------- имитация датчика, канала и батареи ----------

function syncDensityInputs(kg) {
  simDensity.value = fmt(kg, 3);
  simDensityRange.value = String(kg);
}

function syncTempInputs(celsius) {
  simTemp.value = fmt(celsius, 2);
  simTempRange.value = String(celsius);
}

function syncBatteryInputs(volts) {
  simBattery.value = fmt(volts, 2);
  simBatteryRange.value = String(volts);
}

function setDensity(kg) {
  const value = Number(kg);
  if (!Number.isFinite(value)) return;
  const clamped = Math.min(3000, Math.max(0, value));
  wasm.emu_sim_set_density(Math.round(clamped * 1000));
  syncDensityInputs(clamped);
  wasm.emu_poll_now();
  draw();
}

function setTemp(celsius) {
  const value = Number(celsius);
  if (!Number.isFinite(value)) return;
  const clamped = Math.min(150, Math.max(-40, value));
  wasm.emu_sim_set_temp(Math.round(clamped * 100));
  syncTempInputs(clamped);
  wasm.emu_poll_now();
  draw();
}

function setFault(value) {
  wasm.emu_sim_set_fault(Number(value));
  wasm.emu_poll_now();
  draw();
}

function setLinkFault(value) {
  wasm.emu_sim_set_link_fault(Number(value));
  wasm.emu_poll_now();
  draw();
}

function setDataError(on) {
  wasm.emu_sim_set_data_error(on ? 1 : 0);
  wasm.emu_poll_now();
  draw();
}

function setBattery(volts) {
  const value = Number(volts);
  if (!Number.isFinite(value)) return;
  const clamped = Math.min(3.3, Math.max(1.5, value));
  wasm.emu_sim_set_battery_mv(Math.round(clamped * 1000));
  syncBatteryInputs(clamped);
  wasm.emu_tick(0);
  draw();
}

function localEpoch() {
  const now = new Date();
  return Math.floor(
    Date.UTC(
      now.getFullYear(),
      now.getMonth(),
      now.getDate(),
      now.getHours(),
      now.getMinutes(),
      now.getSeconds(),
    ) / 1000,
  );
}

function setClock(epoch) {
  wasm.emu_clock_set(epoch);
  wasm.emu_tick(0);
  draw();
}

function setTimeNow() {
  setClock(localEpoch());
}

function pollNow() {
  wasm.emu_poll_now();
  draw();
}

// ---------- журнал и CSV ----------

function csv() {
  const lines = ["seq,timestamp,datetime,density_kg_m3,temperature_C,quality,status,source"];
  const count = wasm.emu_journal_count();
  const newest = count > 0 ? readEntry(count - 1) : null;
  for (const e of journalEntries(count, newest ? newest.seq : 0)) {
    const row = [
      e.seq,
      e.timestamp,
      formatEpoch(e.timestamp),
      fmt(e.densityMkg / 1000, 3),
      fmt(e.tempC100 / 100, 2),
      e.quality,
      `0x${e.status.toString(16).padStart(4, "0")}`,
      SOURCE_CSV[e.src] ?? "UNKNOWN",
    ];
    lines.push(row.join(","));
  }
  return `${lines.join("\n")}\n`;
}

/** Имя файла выгрузки: plotnomer-journal-YYYY-MM-DD_HH-MM-SS.csv (локальное время). */
function csvFilename(date = new Date()) {
  const y = String(date.getFullYear()).padStart(4, "0");
  const day = `${p2(date.getMonth() + 1)}-${p2(date.getDate())}`;
  const time = `${p2(date.getHours())}-${p2(date.getMinutes())}-${p2(date.getSeconds())}`;
  return `plotnomer-journal-${y}-${day}_${time}.csv`;
}

function downloadCsv() {
  const blob = new Blob([csv()], { type: "text/csv;charset=utf-8" });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = csvFilename();
  document.body.append(a);
  a.click();
  a.remove();
  URL.revokeObjectURL(url);
}

// ---------- привязка ввода ----------

function isField(target) {
  return (
    target instanceof HTMLInputElement ||
    target instanceof HTMLSelectElement ||
    target instanceof HTMLTextAreaElement
  );
}

function releaseAll() {
  for (const name of Object.keys(BUTTONS)) {
    const el = document.querySelector(`[data-key="${name}"]`);
    if (el?.classList.contains("pressed")) button(name, false);
  }
}

function bindInput() {
  for (const btn of document.querySelectorAll("[data-key]")) {
    const name = btn.dataset.key;
    btn.addEventListener("pointerdown", (e) => {
      ensureAudio();
      btn.setPointerCapture(e.pointerId);
      button(name, true);
    });
    const release = () => {
      if (btn.classList.contains("pressed")) button(name, false);
    };
    btn.addEventListener("pointerup", release);
    btn.addEventListener("pointercancel", release);
    btn.addEventListener("lostpointercapture", release);
  }

  window.addEventListener("keydown", (e) => {
    const name = KEYBOARD[e.key];
    if (!name || isField(e.target)) return;
    e.preventDefault();
    if (!e.repeat) {
      ensureAudio();
      button(name, true);
    }
  });
  window.addEventListener("keyup", (e) => {
    const name = KEYBOARD[e.key];
    if (!name || isField(e.target)) return;
    e.preventDefault();
    button(name, false);
  });
  window.addEventListener("blur", releaseAll);

  simDensity.addEventListener("change", () => setDensity(simDensity.value));
  simDensityRange.addEventListener("input", () => setDensity(simDensityRange.value));
  for (const btn of document.querySelectorAll("[data-density]")) {
    btn.addEventListener("click", () => setDensity(btn.dataset.density));
  }
  simTemp.addEventListener("change", () => setTemp(simTemp.value));
  simTempRange.addEventListener("input", () => setTemp(simTempRange.value));
  for (const btn of document.querySelectorAll("[data-temp]")) {
    btn.addEventListener("click", () => setTemp(btn.dataset.temp));
  }
  simFault.addEventListener("change", () => setFault(simFault.value));
  simLink.addEventListener("change", () => setLinkFault(simLink.value));
  simError.addEventListener("change", () => setDataError(simError.checked));
  simBattery.addEventListener("change", () => setBattery(simBattery.value));
  simBatteryRange.addEventListener("input", () => setBattery(simBatteryRange.value));
  simPoll.addEventListener("click", pollNow);
  timeSync.addEventListener("click", setTimeNow);
  journalDownload.addEventListener("click", downloadCsv);
  journalFilterSelect.addEventListener("change", () => {
    journalFilter = journalFilterSelect.value;
    journalPage = 0;
    journalScan.key = null;
    draw();
  });
  journalPrev.addEventListener("click", () => {
    if (journalPage > 0) {
      journalPage--;
      draw();
    }
  });
  journalNext.addEventListener("click", () => {
    journalPage++;
    draw();
  });
  audioMute.addEventListener("change", () => {
    audioMuted = audioMute.checked;
  });
  colorSelect.addEventListener("change", () => {
    color = COLORS[colorSelect.value] ?? COLORS.white;
    draw();
  });
}

function syncInputs() {
  const s = state();
  syncDensityInputs(s.simDensity);
  syncTempInputs(s.simTemp);
  simFault.value = String(s.simFault);
  simLink.value = String(s.simLinkFault);
  simError.checked = s.simDataError;
  syncBatteryInputs(s.simBatteryMv / 1000);
}

async function loadWasm() {
  const url = new URL("build/emu.wasm", import.meta.url);
  const resp = await fetch(url);
  if (!resp.ok) throw new Error(`${url.pathname}: HTTP ${resp.status}`);
  const bytes = await resp.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {});
  return instance.exports;
}

async function main() {
  try {
    wasm = await loadWasm();
  } catch (err) {
    errorBox.hidden = false;
    errorBox.textContent = `Не удалось загрузить emu.wasm (${err.message}). Соберите: npm run build`;
    console.error(err);
    return;
  }

  wasm.emu_init();
  bindInput();
  syncInputs();
  lastBeepSeq = wasm.emu_beep_seq();
  setTimeNow();
  draw();

  // ?paused=1 — время не идёт само (детерминированные e2e-тесты).
  paused = new URLSearchParams(location.search).has("paused");
  if (!paused) setInterval(() => tick(TICK_MS), TICK_MS);

  // API для тестов и отладки из консоли браузера.
  window.emu = {
    press,
    hold,
    button,
    tick,
    state,
    pixel,
    setDensity,
    setTemp,
    setFault,
    setLinkFault,
    setDataError,
    setBattery,
    setClock,
    setTimeNow,
    pollNow,
    downloadCsv,
    csv,
    ready: true,
  };
  document.body.dataset.ready = "true";
}

main();
