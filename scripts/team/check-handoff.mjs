#!/usr/bin/env node
// Проверка handoff-артефактов: брифы заполнены, отчёты и QA-вердикты существуют.
//   node scripts/team/check-handoff.mjs [--json]
import { existsSync, readFileSync, readdirSync } from "node:fs";
import { join, resolve } from "node:path";

const root = resolve(import.meta.dirname, "../..");
const asJson = process.argv.includes("--json");
const team = JSON.parse(readFileSync(join(root, "team/team.json"), "utf8"));
const required = team.handoff.requiredSections;
const problems = [];
const rows = [];

function read(relative) {
  const path = join(root, relative);
  if (!existsSync(path)) {
    problems.push(`нет файла: ${relative}`);
    return null;
  }
  return readFileSync(path, "utf8");
}

function hasSection(text, section) {
  return new RegExp(`^##\\s+${section}\\s*$`, "m").test(text);
}

for (const task of team.tasks) {
  const handoff = read(task.handoff);
  const result = read(task.result);
  const review = read(task.review);
  let verdict = null;
  if (review) {
    const match = review.match(/Вердикт\*\*:\s*\**\s*([a-z_]+)/i);
    verdict = match ? match[1].toLowerCase() : null;
    if (verdict !== "approve") problems.push(`${task.review}: вердикт «${verdict ?? "не найден"}»`);
  }
  if (handoff) {
    for (const section of required) {
      if (!hasSection(handoff, section)) problems.push(`${task.handoff}: нет раздела «${section}»`);
    }
  }
  rows.push({
    task: task.id,
    handoff: Boolean(handoff),
    result: Boolean(result),
    review: Boolean(review),
    verdict,
  });
}

const handoffDir = join(root, team.handoff.dir);
if (existsSync(handoffDir)) {
  for (const name of readdirSync(handoffDir).filter(
    (file) => /^HO-\d+.*\.md$/.test(file) && !/-result\.md$/.test(file),
  )) {
    const text = readFileSync(join(handoffDir, name), "utf8");
    if (!text.startsWith("# Handoff:")) problems.push(`${name}: нет заголовка «# Handoff:»`);
  }
}

if (asJson) {
  console.log(JSON.stringify({ ok: problems.length === 0, rows, problems }, null, 2));
} else {
  console.log("| Задача | Бриф | Отчёт | QA | Вердикт |");
  console.log("| ------ | ---- | ----- | -- | ------- |");
  for (const row of rows) {
    const mark = (value) => (value ? "✅" : "❌");
    console.log(
      `| ${row.task} | ${mark(row.handoff)} | ${mark(row.result)} | ${mark(row.review)} | ${
        row.verdict ?? "—"
      } |`,
    );
  }
  if (problems.length) {
    console.error("\nПроблемы:");
    for (const problem of problems) console.error(`- ${problem}`);
  } else {
    console.log("\nhandoff: ok");
  }
}
process.exit(problems.length === 0 ? 0 : 1);
