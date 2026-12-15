// E2E: панель журнала в эмуляторе — фильтр по источнику, страницы и выгрузка CSV.
import { readFile } from "node:fs/promises";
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

/** Включить запись журнала удержанием ОК на главном экране. */
async function startRecording(page) {
  await emu(page, "hold", "ok", 1000);
  expect((await state(page)).recording).toBe(true);
}

/** Записи журнала, созданные через эмулятор: 2 INTERVAL и вход/выход ALARM. */
async function mixedJournal(page) {
  await startRecording(page);
  await emu(page, "tick", 10000); // INTERVAL
  await emu(page, "setDensity", 1200); // вход в тревогу → ALARM
  await emu(page, "setDensity", 1000); // выход из тревоги → ALARM
  await emu(page, "tick", 10000); // INTERVAL
}

test("журнал: фильтр по источнику, пустой результат и сброс страницы", async ({ page }) => {
  const problems = await openEmulator(page);

  // Пустой журнал: сводка, пустое состояние, кнопки недоступны.
  await expect(page.getByTestId("journal-summary")).toHaveText("0 / 100000");
  await expect(page.getByTestId("journal-preview")).toContainText("Журнал пуст");
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 1");
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  await mixedJournal(page);
  await expect(page.getByTestId("journal-summary")).toHaveText("4 / 100000");

  const rows = page.getByTestId("journal-preview").locator("tr");
  await expect(rows).toHaveCount(4);

  // Фильтр «тревога»: только ALARM и сводка «M из N».
  await page.getByTestId("journal-filter").selectOption("1");
  await expect(page.getByTestId("journal-summary")).toHaveText("2 из 4");
  await expect(rows).toHaveCount(2);
  for (let i = 0; i < 2; i++) {
    await expect(rows.nth(i).locator("td").nth(3)).toHaveText("тревога");
  }

  // Фильтр «вручную»: таких записей нет.
  await page.getByTestId("journal-filter").selectOption("3");
  await expect(page.getByTestId("journal-summary")).toHaveText("0 из 4");
  await expect(page.getByTestId("journal-preview")).toContainText("Нет записей по фильтру");
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 1");
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  // Фильтр «измерение»: только плановые записи.
  await page.getByTestId("journal-filter").selectOption("0");
  await expect(page.getByTestId("journal-summary")).toHaveText("2 из 4");
  await expect(rows).toHaveCount(2);
  for (let i = 0; i < 2; i++) {
    await expect(rows.nth(i).locator("td").nth(3)).toHaveText("инт.");
  }

  // Без фильтра — прежний формат сводки и все записи.
  await page.getByTestId("journal-filter").selectOption("");
  await expect(page.getByTestId("journal-summary")).toHaveText("4 / 100000");
  await expect(rows).toHaveCount(4);

  expect(problems).toEqual([]);
});

test("журнал: постраничный просмотр по 10 записей и границы", async ({ page }) => {
  const problems = await openEmulator(page);
  await startRecording(page);
  await page.evaluate(() => {
    for (let i = 0; i < 11; i++) window.emu.tick(10000);
  });

  await expect(page.getByTestId("journal-summary")).toHaveText("11 / 100000");
  const rows = page.getByTestId("journal-preview").locator("tr");
  await expect(rows).toHaveCount(10);
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 2");
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeEnabled();

  // Вторая страница — остаток, «вперёд» недоступно.
  await page.getByTestId("journal-next").click();
  await expect(rows).toHaveCount(1);
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 2 из 2");
  await expect(page.getByTestId("journal-prev")).toBeEnabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  await page.getByTestId("journal-prev").click();
  await expect(rows).toHaveCount(10);
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 2");

  // Смена фильтра сбрасывает страницу на первую, пустой фильтр — кнопки недоступны.
  await page.getByTestId("journal-next").click();
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 2 из 2");
  await page.getByTestId("journal-filter").selectOption("1");
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 1");
  await expect(page.getByTestId("journal-preview")).toContainText("Нет записей по фильтру");
  await expect(page.getByTestId("journal-prev")).toBeDisabled();
  await expect(page.getByTestId("journal-next")).toBeDisabled();

  await page.getByTestId("journal-filter").selectOption("");
  await expect(page.getByTestId("journal-page")).toHaveText("Стр. 1 из 2");
  await expect(rows).toHaveCount(10);

  expect(problems).toEqual([]);
});

test("журнал: CSV выгружает только отфильтрованные записи с меткой времени в имени", async ({
  page,
}) => {
  const problems = await openEmulator(page);
  await mixedJournal(page);
  await expect(page.getByTestId("journal-summary")).toHaveText("4 / 100000");

  await page.getByTestId("journal-filter").selectOption("1");
  await expect(page.getByTestId("journal-summary")).toHaveText("2 из 4");

  const [download] = await Promise.all([
    page.waitForEvent("download"),
    page.getByTestId("journal-download").click(),
  ]);
  expect(download.suggestedFilename()).toMatch(
    /^plotnomer-journal-\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2}\.csv$/,
  );
  const path = await download.path();
  expect(path).toBeTruthy();
  const csv = await readFile(path, "utf8");
  const lines = csv.trim().split("\n");
  expect(lines[0]).toBe("seq,timestamp,datetime,density_kg_m3,temperature_C,quality,status,source");
  expect(lines).toHaveLength(3);
  for (const line of lines.slice(1)) expect(line).toContain("ALARM");
  expect(csv).not.toContain("INTERVAL");

  // Без фильтра выгружается весь журнал, как раньше.
  await page.getByTestId("journal-filter").selectOption("");
  const [allDownload] = await Promise.all([
    page.waitForEvent("download"),
    page.getByTestId("journal-download").click(),
  ]);
  const allCsv = await readFile(await allDownload.path(), "utf8");
  expect(allCsv.trim().split("\n")).toHaveLength(5);
  expect(allCsv).toContain("INTERVAL");
  expect(allCsv).toContain("ALARM");

  expect(problems).toEqual([]);
});
