#!/usr/bin/env node
// Контроль бюджета агента по его сессии DSH. Возвращает 1 при перерасходе.
//   node scripts/team/budget.mjs --role frontend
//   node scripts/team/budget.mjs --role qa --budget 90000 --minutes 30
//   node scripts/team/budget.mjs --role backend --cwd .worktrees/backend
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs";
import { join, resolve } from "node:path";

const root = resolve(import.meta.dirname, "../..");
const argv = process.argv.slice(2);
const value = (flag, fallback) => {
  const index = argv.indexOf(flag);
  return index >= 0 && argv[index + 1] ? argv[index + 1] : fallback;
};
const team = JSON.parse(readFileSync(join(root, "team/team.json"), "utf8"));
const role = value("--role", null);
if (!role) {
  console.error(
    "Использование: node scripts/team/budget.mjs --role <backend|frontend|qa|orchestrator>",
  );
  process.exit(1);
}
const cwd = resolve(value("--cwd", process.cwd()));
const dshHome = value(
  "--dsh-home",
  process.env.DSH_HOME ?? join(process.env.USERPROFILE ?? "", ".dsh"),
);
const cacheDir = join(dshHome, "storages", "session_projcache", "sessions");
const defaults = {
  backend: [team.budgets.taskTokens, team.budgets.taskMinutes],
  frontend: [team.budgets.taskTokens, team.budgets.taskMinutes],
  "bench-solo": [team.budgets.taskTokens * 2, team.budgets.taskMinutes * 2],
  qa: [team.budgets.qaTokens, team.budgets.qaMinutes],
  orchestrator: [team.budgets.orchestratorTokens, null],
};
const [defaultTokens, defaultMinutes] = defaults[role] ?? [team.budgets.taskTokens, null];
const budgetTokens = Number(value("--budget", defaultTokens));
const budgetMinutes = value("--minutes", defaultMinutes);
const warnAt = (team.budgets.warnAtPercent ?? 80) / 100;

if (!existsSync(cacheDir)) {
  console.error(`budget: нет кэша DSH: ${cacheDir}`);
  process.exit(1);
}
const normalizedCwd = cwd.replaceAll("\\", "/").toLowerCase();
const sessions = [];
for (const name of readdirSync(cacheDir).filter((file) => file.endsWith(".json"))) {
  let record;
  try {
    const parsed = JSON.parse(readFileSync(join(cacheDir, name), "utf8"));
    record = parsed.record ?? parsed;
  } catch {
    continue;
  }
  const sessionCwd = (record.rows?.workingDirectory?.val ?? record.identity?.cwd ?? "")
    .replaceAll("\\", "/")
    .toLowerCase();
  if (sessionCwd !== normalizedCwd) continue;
  const totals = record.rows?.tokenUsage?.val?.totals;
  if (!totals) continue;
  const billable = (totals.uncachedInputTokens ?? 0) + (totals.outputTokens ?? 0);
  sessions.push({
    file: name,
    createdAt: record.identity?.createdAt ?? 0,
    billable,
    uncached: totals.uncachedInputTokens ?? 0,
    output: totals.outputTokens ?? 0,
  });
}
if (sessions.length === 0) {
  console.error(`budget: не найдено сессий для ${cwd}`);
  process.exit(1);
}
sessions.sort((a, b) => b.createdAt - a.createdAt);
const session = sessions[0];
const endedAt = statSync(join(cacheDir, session.file)).mtimeMs;
const minutes = (endedAt - session.createdAt) / 60_000;
const tokenShare = session.billable / budgetTokens;
const timeShare = budgetMinutes ? minutes / budgetMinutes : 0;
const share = Math.max(tokenShare, timeShare);
const verdict = share >= 1 ? "FAIL" : share >= warnAt ? "WARN" : "OK";

console.log(
  [
    `budget: роль ${role}, сессия ${session.file.replace(".json", "")}`,
    `  токены: ${session.billable} из ${budgetTokens} (${(tokenShare * 100).toFixed(1)}%)`,
    `  время: ${minutes.toFixed(1)} мин${budgetMinutes ? ` из ${budgetMinutes}` : ""}`,
    `  вердикт: ${verdict}`,
  ].join("\n"),
);
if (verdict === "FAIL") {
  console.error("budget: перерасход — остановись, оформи HITL и не начинай новую работу.");
  process.exit(1);
}
process.exit(0);
