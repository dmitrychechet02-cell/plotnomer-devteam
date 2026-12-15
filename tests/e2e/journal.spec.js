// E2E: журнал эмулятора — фильтр по источнику, постраничный просмотр и CSV по фильтру.
import { readFileSync } from "node:fs";

import { expect, test } from "@playwright/test";

/** Открыть эмулятор с остановленным временем и собирать ошибки консоли. */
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
const preview = (page) => page.getByTestId("journal-preview").locator("tr");

/** Включить запись журнала удержанием ОК на главном экране. */
async function startRecording(page) {
  await emu(page, "hold", "ok", 1000);
  expect((await state(page)).recording).toBe(true);
}

/** Записи разных источников: два события тревоги и одна плановая запись. */
async function fillMixedJournal(page) {
  await startRecording(page);
  await emu(page, "setDensity", 1200); // вход в тревогу
  await emu(page, "setDensity", 1000); // выход из тревоги
  await emu(page, "tick", 10000); // плановая запись INTERVAL
  expect((await state(page)).journalCount).toBe(3);
}

const CSV_HEADER = "seq,timestamp,datetime,density_kg_m3,temperature_C,quality,status,source";
const CSV_NAME = /^plotnomer-journal-\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2}\.csv$/;

test("журнал: фильтр по источнику, сводка, пагинация и пустой результат", async ({ page }) => {
  const problems = await openEmulator(page);
  await fillMixedJournal(page);

  await expect(page.getByTestId("journal-summary")).toHaveText("3 / 100000");
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 1");
  await expect(preview(page)).toHaveCount(3);

  // «Тревога»: в таблице только ALARM, сводка «M из N».
  await page.getByTestId("journal-filter").selectOption("1");
  await expect(page.getByTestId("journal-summary")).toHaveText("2 из 3");
  await expect(preview(page)).toHaveCount(2);
  for (const row of await preview(page).all()) {
    await expect(row.locator("td").nth(3)).toHaveText("тревога");
  }
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  // «Вручную»: записей нет — пустое состояние и кнопки недоступны.
  await page.getByTestId("journal-filter").selectOption("3");
  await expect(page.getByTestId("journal-summary")).toHaveText("0 из 3");
  await expect(preview(page)).toHaveCount(1);
  await expect(page.getByTestId("journal-preview")).toContainText("Нет записей по фильтру");
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 1");

  expect(problems).toEqual([]);
});

test("журнал: пагинация по 10 записей, новые первыми, кнопки на границах", async ({ page }) => {
  const problems = await openEmulator(page);
  await startRecording(page);
  for (let i = 0; i < 11; i++) {
    await emu(page, "tick", 10000);
  }
  expect((await state(page)).journalCount).toBe(11);
  await expect(page.getByTestId("journal-summary")).toHaveText("11 / 100000");

  // Страница 1: 10 строк, «назад» недоступна.
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 2");
  await expect(preview(page)).toHaveCount(10);
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeEnabled();

  // Страница 2: одна (самая старая) запись, «вперёд» недоступна.
  await page.getByTestId("journal-next").click();
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 2 из 2");
  await expect(preview(page)).toHaveCount(1);
  await expect(page.getByTestId("journal-prev")).toBeEnabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  // Назад на первую страницу; смена фильтра сбрасывает страницу.
  await page.getByTestId("journal-prev").click();
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 2");
  await page.getByTestId("journal-next").click();
  await page.getByTestId("journal-filter").selectOption("0");
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 2");
  await expect(page.getByTestId("journal-summary")).toHaveText("11 из 11");

  expect(problems).toEqual([]);
});

test("журнал: CSV по фильтру, все записи и имя файла с меткой времени", async ({ page }) => {
  const problems = await openEmulator(page);
  await fillMixedJournal(page);

  // Добавим запись ERROR: потеря связи после трёх неудачных опросов.
  await page.getByTestId("sim-link").selectOption("1");
  await page.getByTestId("sim-poll").click();
  await page.getByTestId("sim-poll").click();
  await page.getByTestId("sim-link").selectOption("0");
  expect((await state(page)).journalCount).toBe(4);

  // Выгрузка с фильтром «Тревога» — только отфильтрованные строки.
  await page.getByTestId("journal-filter").selectOption("1");
  await expect(page.getByTestId("journal-summary")).toHaveText("2 из 4");
  const filteredPromise = page.waitForEvent("download");
  await page.getByTestId("journal-download").click();
  const filtered = await filteredPromise;
  expect(filtered.suggestedFilename()).toMatch(CSV_NAME);
  const filteredText = readFileSync(await filtered.path(), "utf8");
  const filteredLines = filteredText.trim().split("\n");
  expect(filteredLines[0]).toBe(CSV_HEADER);
  expect(filteredLines).toHaveLength(3);
  for (const line of filteredLines.slice(1)) {
    expect(line).toContain("ALARM");
    expect(line).not.toContain("INTERVAL");
    expect(line).not.toContain("ERROR");
  }

  // Без фильтра — весь журнал, как раньше, и тоже имя с меткой времени.
  await page.getByTestId("journal-filter").selectOption("");
  await expect(page.getByTestId("journal-summary")).toHaveText("4 / 100000");
  const allPromise = page.waitForEvent("download");
  await page.getByTestId("journal-download").click();
  const all = await allPromise;
  expect(all.suggestedFilename()).toMatch(CSV_NAME);
  const allText = readFileSync(await all.path(), "utf8");
  const allLines = allText.trim().split("\n");
  expect(allLines[0]).toBe(CSV_HEADER);
  expect(allLines).toHaveLength(5);
  const sources = allLines.slice(1).map((line) => line.split(",").at(-1));
  expect(sources).toContain("ALARM");
  expect(sources).toContain("INTERVAL");
  expect(sources).toContain("ERROR");

  expect(problems).toEqual([]);
});

test("журнал: пустой журнал — «Журнал пуст» и недоступные кнопки", async ({ page }) => {
  const problems = await openEmulator(page);

  await expect(page.getByTestId("journal-summary")).toHaveText("0 / 100000");
  await expect(preview(page)).toHaveCount(1);
  await expect(page.getByTestId("journal-preview")).toContainText("Журнал пуст");
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 1");
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  await page.getByTestId("journal-filter").selectOption("1");
  await expect(page.getByTestId("journal-summary")).toHaveText("0 из 0");
  await expect(page.getByTestId("journal-preview")).toContainText("Журнал пуст");
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  expect(problems).toEqual([]);
});
