// E2E: настоящее C-ядро (WebAssembly) в браузере — экран, 8 кнопок, датчик, журнал, калибровка.
import { expect, test } from "@playwright/test";

/** Открыть эмулятор с остановленным временем и собрать ошибки консоли. */
async function openEmulator(page) {
  const problems = [];
  page.on("console", (msg) => {
    if (msg.type() === "error" || msg.type() === "warning") problems.push(msg.text());
  });
  page.on("pageerror", (err) => problems.push(err.message));
  await page.goto("/?paused=1");
  await expect(page.locator("body")).toHaveAttribute("data-ready", "true");
  return problems;
}

const state = (page) => page.evaluate(() => window.emu.state());
const emu = (page, fn, ...args) => page.evaluate(([f, a]) => window.emu[f](...a), [fn, args]);
const title = (page) => page.getByTestId("state-title");

/** Главное меню → Калибровка. */
async function openCalibrationMenu(page) {
  await page.getByTestId("key-ok").click();
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click();
  await expect(title(page)).toHaveText("Калибровка");
}

/** В меню калибровки: выбрать пункт «Выполнить» и открыть мастер. */
async function openCalibrationWizard(page) {
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click();
  let s = await state(page);
  expect(s.screen).toBe("calib");
}

test("главный экран: плотность, температура, имитация тракта и без ошибок в консоли", async ({
  page,
}) => {
  const problems = await openEmulator(page);

  let s = await state(page);
  expect(s.screen).toBe("home");
  expect(s.on).toBe(true);
  expect(s.measValid).toBe(true);
  expect(s.density).toBeCloseTo(1007, 0);
  expect(s.temp).toBeCloseTo(25, 0);
  await expect(title(page)).toHaveText("Главный экран");

  await page.getByTestId("sim-error").uncheck();
  s = await state(page);
  expect(s.density).toBeCloseTo(1000, 0);
  await expect(page.getByTestId("state-density")).toContainText("1000.00 кг/м³");
  await expect(page.getByTestId("state-temp")).toContainText("25.00 °C");

  // Canvas действительно что-то нарисовал.
  const lit = await page.evaluate(() => {
    const c = document.getElementById("screen");
    const d = c.getContext("2d").getImageData(0, 0, c.width, c.height).data;
    let n = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] > 100) n++;
    return n;
  });
  expect(lit).toBeGreaterThan(1000);

  expect(problems).toEqual([]);
});

test("восемь кнопок: меню, назад, ярлыки главного экрана и экран заряда", async ({ page }) => {
  const problems = await openEmulator(page);

  await page.getByTestId("key-ok").click();
  await expect(title(page)).toHaveText("Меню");
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click();
  await expect(title(page)).toHaveText("Настройки");
  await page.getByTestId("key-back").click();
  await expect(title(page)).toHaveText("Меню");
  await page.getByTestId("key-back").click();
  await expect(title(page)).toHaveText("Главный экран");

  await page.getByTestId("key-left").click();
  await expect(title(page)).toHaveText("Журнал");
  await page.getByTestId("key-back").click();
  await expect(title(page)).toHaveText("Главный экран");

  await page.getByTestId("key-right").click();
  await expect(title(page)).toHaveText("Диагностика 1/3");
  await page.getByTestId("key-right").click();
  await expect(title(page)).toHaveText("Диагностика 2/3");
  await page.getByTestId("key-back").click();
  await expect(title(page)).toHaveText("Главный экран");

  await page.getByTestId("key-charge").click();
  await expect(title(page)).toHaveText("Батарея");
  await page.getByTestId("key-charge").click();
  await expect(title(page)).toHaveText("Главный экран");

  expect(problems).toEqual([]);
});

test("питание: удержание выключает/включает, короткое гасит экран, кнопка будит", async ({
  page,
}) => {
  const problems = await openEmulator(page);

  await emu(page, "hold", "power", 1500);
  let s = await state(page);
  expect(s.on).toBe(false);
  expect(s.screenOn).toBe(false);
  await expect(title(page)).toHaveText("—");
  await expect(page.getByTestId("state-power")).toHaveText("выключен");

  await page.getByTestId("key-ok").click(); // выключенный прибор кнопки не слышит
  expect((await state(page)).on).toBe(false);

  await emu(page, "hold", "power", 1500);
  s = await state(page);
  expect(s.on).toBe(true);
  expect(s.screen).toBe("home");

  await page.getByTestId("key-power").click(); // коротко — погасить экран
  s = await state(page);
  expect(s.on).toBe(true);
  expect(s.screenOn).toBe(false);
  await expect(title(page)).toHaveText("экран погашен");
  await page.getByTestId("key-up").click(); // пробуждение; нажатие поглощается
  await expect(title(page)).toHaveText("Главный экран");

  expect(problems).toEqual([]);
});

test("ошибки датчика и потеря связи по RS-485", async ({ page }) => {
  const problems = await openEmulator(page);

  await page.getByTestId("sim-fault").selectOption("4"); // вне диапазона
  let s = await state(page);
  expect(s.measValid).toBe(false);
  expect(s.warningText).toBe("Вне диапазона");
  await expect(page.getByTestId("state-status")).toHaveText("Вне диапазона");

  await page.getByTestId("sim-fault").selectOption("3"); // нет калибровки
  s = await state(page);
  expect(s.measValid).toBe(true);
  expect(s.warningText).toBe("Нет калибровки");
  await expect(page.getByTestId("state-density")).toContainText("кг/м³");

  await page.getByTestId("sim-fault").selectOption("0");
  await page.getByTestId("sim-link").selectOption("1"); // нет ответа, один цикл уже прошёл
  s = await state(page);
  expect(s.linkOk).toBe(true);
  expect(s.failCycles).toBe(1);
  await page.getByTestId("sim-poll").click();
  await page.getByTestId("sim-poll").click();
  s = await state(page);
  expect(s.linkOk).toBe(false);
  expect(s.failCycles).toBe(3);
  expect(s.measValid).toBe(false);
  await expect(page.getByTestId("state-link")).toContainText("нет связи");
  await expect(title(page)).toHaveText("Главный экран");

  await page.getByTestId("sim-link").selectOption("0");
  s = await state(page);
  expect(s.linkOk).toBe(true);
  expect(s.measValid).toBe(true);

  expect(problems).toEqual([]);
});

test("тревога по порогам и запись журнала с выгрузкой CSV", async ({ page }) => {
  const problems = await openEmulator(page);

  await page.getByTestId("sim-density-brine").click(); // 1200 кг/м³ выше верхнего порога
  let s = await state(page);
  expect(s.alarm).toBe(true);
  await expect(page.getByTestId("state-status")).toContainText("АВАРИЯ");

  await emu(page, "setDensity", 1000);
  s = await state(page);
  expect(s.alarm).toBe(false);

  // Удержание ОК на главном экране включает запись журнала.
  await emu(page, "hold", "ok", 1000);
  s = await state(page);
  expect(s.recording).toBe(true);
  await emu(page, "tick", 10000);
  await emu(page, "tick", 10000);
  s = await state(page);
  expect(s.journalCount).toBe(2);
  await expect(page.getByTestId("journal-summary")).toHaveText("2 / 100000");

  const csv = await emu(page, "csv");
  const lines = csv.trim().split("\n");
  expect(lines[0]).toBe("seq,timestamp,datetime,density_kg_m3,temperature_C,quality,status,source");
  expect(lines.length).toBe(3);
  expect(lines[1]).toContain("INTERVAL");
  await expect(page.getByTestId("journal-preview").locator("tr")).toHaveCount(2);

  await page.getByTestId("key-left").click();
  await expect(title(page)).toHaveText("Журнал 1/2");
  await page.getByTestId("key-ok").click();
  await expect(title(page)).toHaveText("Запись 2");
  await page.getByTestId("key-back").click();
  await expect(title(page)).toHaveText("Журнал 1/2");
  await page.getByTestId("key-back").click();
  await expect(title(page)).toHaveText("Главный экран");

  expect(problems).toEqual([]);
});

test("калибровка по воздуху и воде убирает погрешность тракта", async ({ page }) => {
  const problems = await openEmulator(page);

  await page.getByTestId("sim-density-air").click(); // 1.2 кг/м³, эталон 1.2
  await openCalibrationMenu(page);
  await openCalibrationWizard(page);
  await expect(title(page)).toHaveText("Калибровка");
  await page.getByTestId("key-ok").click(); // CAL_START + CAL_STOP
  await expect(title(page)).toHaveText("Результат");
  let s = await state(page);
  expect(s.calCfgValid).toBe(true);
  expect(s.calZero).toBe(2006);
  expect(s.calSpan).toBe(1000);
  await page.getByTestId("key-ok").click(); // готово
  await expect(title(page)).toHaveText("Калибровка");
  expect((await state(page)).screen).toBe("menu");

  // В меню снова выбран пункт «Выполнить» (индекс 2): вверх-вверх → «Среда».
  await page.getByTestId("key-up").click();
  await page.getByTestId("key-up").click();
  await page.getByTestId("key-ok").click(); // Воздух → Вода
  s = await state(page);
  expect(s.calMedium).toBe(1);
  expect(s.calRefD10).toBe(9982);

  await page.getByTestId("sim-density-water").click(); // 998.2 кг/м³
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click();
  await expect(title(page)).toHaveText("Калибровка");
  await page.getByTestId("key-ok").click();
  await expect(title(page)).toHaveText("Результат");
  s = await state(page);
  expect(s.calZero).toBe(2000);
  expect(s.calSpan).toBe(995);
  await page.getByTestId("key-ok").click();

  await emu(page, "setDensity", 1000);
  s = await state(page);
  expect(Math.abs(s.density - 1000)).toBeLessThanOrEqual(0.1);

  expect(problems).toEqual([]);
});

test("питание: предупреждение при 2.1 В и отключение при 1.9 В", async ({ page }) => {
  const problems = await openEmulator(page);

  await emu(page, "setBattery", 2.1);
  let s = await state(page);
  expect(s.batteryPct).toBe(8);
  expect(s.warningText).toBe("Батарея разряжена");
  await expect(page.getByTestId("state-battery")).toContainText("2.10 В");

  await emu(page, "setBattery", 1.9);
  s = await state(page);
  expect(s.on).toBe(false);
  expect(s.screenOn).toBe(false);
  await expect(title(page)).toHaveText("—");

  await emu(page, "setBattery", 3.0);
  await page.getByTestId("key-power").click();
  s = await state(page);
  expect(s.on).toBe(true);
  expect(s.screen).toBe("home");

  expect(problems).toEqual([]);
});

test("единицы г/см³: главный экран, журнал и CSV", async ({ page }) => {
  const problems = await openEmulator(page);
  await page.getByTestId("sim-error").uncheck(); // убираем имитацию погрешности тракта

  let s = await state(page);
  expect(s.densityUnitText).toBe("кг/м³");
  expect(s.densityText).toBe("1000.00");
  await expect(page.getByTestId("state-density")).toHaveText("1000.00 кг/м³");

  // Меню → Настройки → Измерение → Единицы: кг/м³ → г/см³.
  await page.getByTestId("key-ok").click();
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click();
  await page.getByTestId("key-ok").click(); // Измерение
  for (let i = 0; i < 5; i++) await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click();

  s = await state(page);
  expect(s.densityUnit).toBe(1);
  expect(s.densityUnitText).toBe("г/см³");
  expect(s.densityText).toBe("1.000");

  await page.getByTestId("key-back").click(); // Настройки
  await page.getByTestId("key-back").click(); // Меню
  await page.getByTestId("key-back").click(); // Главный экран
  await expect(title(page)).toHaveText("Главный экран");
  await expect(page.getByTestId("state-density")).toHaveText("1.000 г/см³");

  // Запись журнала показывает плотность в тех же единицах.
  await emu(page, "hold", "ok", 1000);
  await emu(page, "tick", 10000);
  s = await state(page);
  expect(s.recording).toBe(true);
  await page.getByTestId("key-left").click();
  await expect(page.getByTestId("journal-preview").locator("tr")).toHaveCount(1);
  await expect(
    page.getByTestId("journal-preview").locator("tr").first().locator("td").nth(1),
  ).toHaveText("1.000");

  // CSV — данные журнала в кг/м³, формат не зависит от настроек отображения.
  const csv = await emu(page, "csv");
  expect(csv).toContain("density_kg_m3");
  expect(csv.split("\n")[1]).toContain("1000.000");

  await page.getByTestId("key-back").click();
  await page.getByTestId("key-back").click();
  await expect(title(page)).toHaveText("Главный экран");

  expect(problems).toEqual([]);
});

test("таймаут экрана и настройка даты/времени", async ({ page }) => {
  const problems = await openEmulator(page);

  await emu(page, "tick", 59900);
  expect((await state(page)).screenOn).toBe(true);
  await emu(page, "tick", 100);
  let s = await state(page);
  expect(s.screenOn).toBe(false);
  expect(s.on).toBe(true);
  await expect(title(page)).toHaveText("экран погашен");
  await page.getByTestId("key-down").click();
  await expect(title(page)).toHaveText("Главный экран");

  await emu(page, "setClock", Date.UTC(2026, 0, 1, 0, 0, 0) / 1000);
  s = await state(page);
  expect(s.screen).toBe("home");
  await page.getByTestId("key-ok").click();
  await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click(); // Настройки
  for (let i = 0; i < 4; i++) await page.getByTestId("key-down").click();
  await page.getByTestId("key-ok").click(); // Дата/время
  await expect(title(page)).toHaveText("Дата и время");
  await page.getByTestId("key-right").click(); // месяц
  await page.getByTestId("key-right").click(); // год
  await page.getByTestId("key-right").click(); // часы
  await page.getByTestId("key-up").click(); // 00 → 01
  await page.getByTestId("key-ok").click(); // сохранить
  s = await state(page);
  expect(s.time).toBe(Date.UTC(2026, 0, 1, 1, 0, 0) / 1000);
  expect(s.screen).toBe("menu");

  expect(problems).toEqual([]);
});
