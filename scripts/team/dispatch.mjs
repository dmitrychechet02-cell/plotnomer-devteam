#!/usr/bin/env node
// Собирает промпт для запуска агента из handoff-файла (источник истины — файлы, не пересказ).
//   node scripts/team/dispatch.mjs HO-001-backend
import { existsSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";

const root = resolve(import.meta.dirname, "../..");
const taskId = process.argv[2];
if (!taskId) {
  console.error("Использование: node scripts/team/dispatch.mjs <HO-...>");
  process.exit(1);
}
const team = JSON.parse(readFileSync(join(root, "team/team.json"), "utf8"));
const task = team.tasks.find((item) => item.id === taskId || item.id.startsWith(taskId));
if (!task) {
  console.error(`dispatch: задача ${taskId} не найдена в team/team.json`);
  process.exit(1);
}
const role = team.roles.find((item) => item.id === task.role);
if (!role) {
  console.error(`dispatch: роль ${task.role} не найдена`);
  process.exit(1);
}
for (const path of [role.rules, task.handoff]) {
  if (!existsSync(join(root, path))) {
    console.error(`dispatch: нет файла ${path}`);
    process.exit(1);
  }
}
const read = (path) => readFileSync(join(root, path), "utf8");
console.log(
  [
    `Ты — агент ${role.title} (${role.id}).`,
    `Рабочая директория: ${task.worktree}. Ветка: ${task.branch}.`,
    "",
    "Источник истины — файлы ниже. Сначала прочитай их полностью, затем работай по handoff.",
    "Не выходи за границы задачи, не ослабляй проверки, не пуши и не мерджи.",
    "В конце заполни отчёт и закоммить свою ветку.",
    "",
    `### Роль: ${role.rules}`,
    read(role.rules),
    "",
    `### Handoff: ${task.handoff}`,
    read(task.handoff),
  ].join("\n"),
);
