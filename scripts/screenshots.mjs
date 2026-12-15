// Снимки экранов прибора для документации: node scripts/screenshots.mjs
// Нужен собранный web/build/emu.wasm (npm run build). Пишет в docs/screenshots/.
// Путь к Chromium можно задать в PW_CHROMIUM (иначе — браузер Playwright по умолчанию).
import { mkdirSync } from "node:fs";
import { spawn } from "node:child_process";
import { join, resolve } from "node:path";
import { chromium } from "@playwright/test";

const root = resolve(import.meta.dirname, "..");
const outDir = join(root, "docs/screenshots");
const PORT = 4174;
const URL = `http://localhost:${PORT}/?paused=1`;
mkdirSync(outDir, { recursive: true });

const server = spawn(process.execPath, [join(root, "scripts/serve.mjs"), String(PORT)], {
  cwd: root,
  stdio: "ignore",
});
await new Promise((r) => setTimeout(r, 600));

const browser = await chromium.launch(
  process.env.PW_CHROMIUM ? { executablePath: process.env.PW_CHROMIUM } : {},
);
try {
  const page = await browser.newPage({ viewport: { width: 1180, height: 980 } });
  const problems = [];
  page.on("console", (msg) => {
    if (msg.type() === "error" || msg.type() === "warning") problems.push(msg.text());
  });
  page.on("pageerror", (err) => problems.push(err.message));

  const emu = (fn, ...args) => page.evaluate(([f, a]) => window.emu[f](...a), [fn, args]);
  const shot = (name) => page.getByTestId("screen").screenshot({ path: join(outDir, name) });
  const press = async (...keys) => {
    for (const k of keys) await emu("press", k);
  };
  const hold = (key, ms) => emu("hold", key, ms);
  const tick = (ms) => emu("tick", ms);
  const fresh = async () => {
    await page.goto(URL);
    await page.waitForSelector("body[data-ready=true]");
    await emu("setClock", Math.floor(Date.UTC(2026, 11, 14, 12, 30, 0) / 1000));
    await emu("tick", 0);
  };

  /* Главный экран и общий вид. */
  await fresh();
  await page.screenshot({ path: join(outDir, "emulator.png"), fullPage: true });
  await shot("screen-home.png");

  /* Меню и настройки. */
  await press("ok");
  await shot("screen-menu.png");
  await press("down", "ok");
  await shot("screen-settings.png");
  await press("ok");
  await shot("screen-settings-measure.png");
  await press("back", "back", "back");

  /* Калибровка по воздуху. */
  await fresh();
  await emu("setDensity", 1.2);
  await press("ok", "down", "down", "ok");
  await shot("screen-calib-menu.png");
  await press("down", "down", "ok");
  await shot("screen-calib-point.png");
  await press("ok");
  await shot("screen-calib-result.png");
  await press("ok");
  await tick(1700);
  await press("down", "ok");
  await shot("screen-calib-data.png");
  await press("back", "back", "back", "back");

  /* Журнал: запись, список, карточка и состояние. */
  await fresh();
  await hold("ok", 1000);
  await tick(10000);
  await tick(10000);
  await press("left");
  await shot("screen-journal.png");
  await press("ok");
  await shot("screen-journal-record.png");
  await press("back", "back");
  await press("ok", "ok", "down", "down", "ok");
  await shot("screen-journal-state.png");
  await press("back", "back", "back");

  /* Подтверждение очистки журнала. */
  await press("ok", "ok", "down", "down", "down", "ok");
  await shot("screen-confirm.png");
  await press("back", "back", "back");

  /* Диагностика: три страницы. */
  await press("right");
  await shot("screen-diag.png");
  await press("right");
  await shot("screen-diag-signal.png");
  await press("right");
  await shot("screen-diag-sensor.png");
  await press("back");

  /* Об устройстве (по кругу вверх из главного меню). */
  await press("ok", "up", "ok");
  await shot("screen-about.png");
  await press("back", "back");

  /* Батарея и дата/время. */
  await press("charge");
  await shot("screen-battery.png");
  await press("charge");
  await press("ok", "down", "ok");
  await press("down", "down", "down", "down", "ok");
  await shot("screen-datetime.png");
  await press("back", "back", "back");

  /* Тревога и потеря связи на главном экране. */
  await fresh();
  await emu("setDensity", 1200);
  await shot("screen-alarm.png");
  await fresh();
  await emu("setLinkFault", 1);
  await emu("pollNow");
  await emu("pollNow");
  await shot("screen-no-link.png");

  if (problems.length > 0) {
    throw new Error(`Ошибки в консоли: ${problems.join(" | ")}`);
  }
} finally {
  await browser.close();
  server.kill();
}
console.log(`Снимки: ${outDir}`);
