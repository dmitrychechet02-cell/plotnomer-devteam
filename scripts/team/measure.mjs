#!/usr/bin/env node
// Замер токенов и времени агентов по кэшу сессий DSH (session_projcache).
//   node scripts/team/measure.mjs --cwd-contains .worktrees/backend --since 2026-12-15T14:00:00Z
//   node scripts/team/measure.mjs --json
// Токены: uncachedInputTokens + outputTokens (оплачиваемые), cacheReadTokens — отдельно.
import { existsSync, readdirSync, readFileSync, statSync } from "node:fs";
import { join } from "node:path";

const argv = process.argv.slice(2);
const value = (flag, fallback) => {
  const index = argv.indexOf(flag);
  return index >= 0 && argv[index + 1] ? argv[index + 1] : fallback;
};
const asJson = argv.includes("--json");
const dshHome = value(
  "--dsh-home",
  process.env.DSH_HOME ?? join(process.env.USERPROFILE ?? "", ".dsh"),
);
const cacheDir = join(dshHome, "storages", "session_projcache", "sessions");
const cwdContains = value("--cwd-contains", null);
const since = value("--since", null);
const until = value("--until", null);
const label = value("--label", cwdContains ?? "все сессии");

if (!existsSync(cacheDir)) {
  console.error(`measure: нет кэша сессий DSH: ${cacheDir}`);
  process.exit(1);
}

const sinceMs = since ? Date.parse(since) : -Infinity;
const untilMs = until ? Date.parse(until) : Infinity;

function totalsOf(record) {
  return record.rows?.tokenUsage?.val?.totals ?? null;
}

const sessions = [];
for (const name of readdirSync(cacheDir).filter((file) => file.endsWith(".json"))) {
  let record;
  try {
    const parsed = JSON.parse(readFileSync(join(cacheDir, name), "utf8"));
    record = parsed.record ?? parsed;
  } catch {
    continue;
  }
  const cwd = record.rows?.workingDirectory?.val ?? record.identity?.cwd ?? "";
  const cwdNormalized = cwd.replaceAll("\\", "/");
  const filterNormalized = (cwdContains ?? "").replaceAll("\\", "/");
  const createdAt = record.identity?.createdAt ?? 0;
  if (filterNormalized && !cwdNormalized.includes(filterNormalized)) continue;
  if (createdAt < sinceMs || createdAt > untilMs) continue;
  const totals = totalsOf(record);
  if (!totals) continue;
  const stats = record.rows?.sessionStats?.val ?? {};
  const billable = (totals.uncachedInputTokens ?? 0) + (totals.outputTokens ?? 0);
  sessions.push({
    file: name,
    title: record.rows?.title?.val ?? "",
    cwd,
    createdAt,
    wallMs: Math.max(0, statSync(join(cacheDir, name)).mtimeMs - createdAt),
    uncachedInputTokens: totals.uncachedInputTokens ?? 0,
    outputTokens: totals.outputTokens ?? 0,
    cacheReadTokens: totals.cacheReadTokens ?? 0,
    billableTokens: billable,
    llmMs: stats.llmMs ?? 0,
    toolMs: stats.toolMs ?? 0,
    steps: stats.steps ?? 0,
    turns: stats.turns ?? 0,
  });
}

sessions.sort((a, b) => a.createdAt - b.createdAt);
const sum = (key) => sessions.reduce((acc, session) => acc + session[key], 0);
const total = {
  sessions: sessions.length,
  uncachedInputTokens: sum("uncachedInputTokens"),
  outputTokens: sum("outputTokens"),
  cacheReadTokens: sum("cacheReadTokens"),
  billableTokens: sum("billableTokens"),
  llmMs: sum("llmMs"),
  toolMs: sum("toolMs"),
  steps: sum("steps"),
  turns: sum("turns"),
  wallMs: sessions.reduce((acc, session) => acc + session.wallMs, 0),
};

if (asJson) {
  console.log(JSON.stringify({ label, since, until, cwdContains, sessions, total }, null, 2));
} else {
  console.log(`# Замер: ${label}\n`);
  console.log("| Сессия | created | wall, мин | uncached in | out | cache read | billable |");
  console.log("| ------ | ------- | --------- | ----------- | --- | ---------- | -------- |");
  for (const session of sessions) {
    console.log(
      `| ${session.file.replace(".json", "")} | ${new Date(session.createdAt).toISOString()} | ` +
        `${(session.wallMs / 60_000).toFixed(1)} | ${session.uncachedInputTokens} | ` +
        `${session.outputTokens} | ${session.cacheReadTokens} | ${session.billableTokens} |`,
    );
  }
  console.log(
    `\n**Итого**: сессий ${total.sessions}, биллинг ${total.billableTokens} токенов ` +
      `(вход ${total.uncachedInputTokens} + выход ${total.outputTokens}), ` +
      `cache read ${total.cacheReadTokens}, LLM ${(total.llmMs / 60_000).toFixed(1)} мин, ` +
      `инструменты ${(total.toolMs / 60_000).toFixed(1)} мин, шагов ${total.steps}.`,
  );
}
