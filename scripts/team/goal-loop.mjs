#!/usr/bin/env node
// Фоновая петля /goal: повторяет шаги цели, пока они не зелёные или не исчерпан бюджет.
// Петля не «чинит» код сама: между раундами причину устраняет дежурный агент, а петля
// фиксирует раунды, бюджет и эскалацию. В CI достаточно одного раунда.
//   node scripts/team/goal-loop.mjs --goal nightly --max-rounds 2 --budget-min 25
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { spawnSync } from "node:child_process";

const root = resolve(import.meta.dirname, "../..");
const argv = process.argv.slice(2);
const value = (flag, fallback) => {
  const index = argv.indexOf(flag);
  return index >= 0 && argv[index + 1] ? argv[index + 1] : fallback;
};
const goal = value("--goal", "nightly");
const dryRun = argv.includes("--dry-run");
const configPath = join(root, "team", "goals", `${goal}.json`);
if (!existsSync(configPath)) {
  console.error(`goal-loop: нет конфига ${configPath}`);
  process.exit(1);
}
const config = JSON.parse(readFileSync(configPath, "utf8"));
const maxRounds = Number(value("--max-rounds", config.maxRounds ?? 1));
const budgetMinutes = Number(value("--budget-min", config.budgetMinutes ?? 20));
const stateDir = join(root, "build", "goal-loop");
mkdirSync(stateDir, { recursive: true });
const stamp = new Date().toISOString().replace(/[:.]/g, "-");
const logPath = join(stateDir, `${goal}-${stamp}.jsonl`);
const summaryPath = join(stateDir, `${goal}-${stamp}-summary.json`);

function record(entry) {
  writeFileSync(logPath, `${JSON.stringify(entry)}\n`, { flag: "a" });
}

function runStep(step) {
  const timeout = (step.timeoutMinutes ?? 10) * 60_000;
  const started = Date.now();
  console.log(`\n[${goal}] шаг ${step.name}: ${step.command} ${step.args.join(" ")}`);
  const result = spawnSync(step.command, step.args, {
    cwd: root,
    stdio: "inherit",
    timeout,
    env: process.env,
  });
  const entry = {
    goal,
    step: step.name,
    command: [step.command, ...step.args].join(" "),
    status: result.status ?? 1,
    signal: result.signal ?? null,
    error: result.error?.message ?? null,
    durationMs: Date.now() - started,
    at: new Date().toISOString(),
  };
  record(entry);
  return entry;
}

if (dryRun) {
  console.log(`goal: ${goal} (${config.description ?? ""})`);
  for (const step of config.steps)
    console.log(`- ${step.name}: ${step.command} ${step.args.join(" ")}`);
  process.exit(0);
}

const startedAt = Date.now();
let rounds = 0;
let failed = null;

while (rounds < maxRounds) {
  rounds++;
  let roundOk = true;
  for (const step of config.steps) {
    const entry = runStep(step);
    if (entry.status !== 0) {
      roundOk = false;
      failed = entry;
      break;
    }
  }
  const spentMinutes = (Date.now() - startedAt) / 60_000;
  console.log(
    `[${goal}] раунд ${rounds}/${maxRounds}: ${roundOk ? "зелёный" : "красный"} ` +
      `(${spentMinutes.toFixed(1)} из ${budgetMinutes} мин)`,
  );
  if (roundOk) break;
  if (spentMinutes >= budgetMinutes) {
    failed = { ...failed, error: "бюджет времени исчерпан" };
    break;
  }
}

const summary = {
  goal,
  rounds,
  maxRounds,
  budgetMinutes,
  durationMs: Date.now() - startedAt,
  ok: !failed,
  failed,
  log: logPath,
  finishedAt: new Date().toISOString(),
};
writeFileSync(summaryPath, `${JSON.stringify(summary, null, 2)}\n`);
console.log(`\n[${goal}] ${summary.ok ? "ok" : "FAILED"} за ${rounds} раунд(а), лог: ${logPath}`);

if (!summary.ok) {
  const hitlPath = config.escalation
    ? join(root, config.escalation)
    : join(stateDir, `HITL-${goal}.md`);
  mkdirSync(join(hitlPath, ".."), { recursive: true });
  writeFileSync(
    hitlPath,
    [
      `# HITL: цель «${goal}» не достигнута`,
      "",
      `- Раундов: ${rounds} из ${maxRounds}`,
      `- Время: ${(summary.durationMs / 60_000).toFixed(1)} мин из ${budgetMinutes}`,
      `- Упавший шаг: ${failed?.step ?? "—"} (${failed?.command ?? "—"})`,
      `- Лог: ${logPath}`,
      "",
      "Нужен человек или дежурный агент: устранить причину и перезапустить петлю.",
      "",
    ].join("\n"),
  );
  console.error(`goal-loop: HITL → ${hitlPath}`);
  process.exit(failed?.error === "бюджет времени исчерпан" ? 2 : 1);
}
process.exit(0);
