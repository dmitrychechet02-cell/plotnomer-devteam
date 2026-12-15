#!/usr/bin/env node
// Управление изолированными рабочими пространствами агентов (git worktrees).
// Примеры:
//   node scripts/team/worktree.mjs add backend feat/alarm-hysteresis feat/devteam
//   node scripts/team/worktree.mjs list
//   node scripts/team/worktree.mjs remove backend
import { closeSync, existsSync, mkdirSync, openSync, readFileSync } from "node:fs";
import { join, resolve, sep } from "node:path";
import { spawnSync } from "node:child_process";

const root = resolve(import.meta.dirname, "../..");
const worktreesDir = join(root, ".worktrees");
const outPath = join(root, "build/tmp-worktree.log");
const errPath = join(root, "build/tmp-worktree.err.log");

function capture(args) {
  mkdirSync(join(root, "build"), { recursive: true });
  const out = openSync(outPath, "w");
  const err = openSync(errPath, "w");
  let result;
  try {
    result = spawnSync("git", args, { cwd: root, stdio: ["ignore", out, err] });
  } finally {
    closeSync(out);
    closeSync(err);
  }
  return {
    status: result.status ?? 1,
    out: readFileSync(outPath, "utf8"),
    err: readFileSync(errPath, "utf8"),
  };
}

function git(args) {
  const result = spawnSync("git", args, { cwd: root, stdio: "inherit" });
  if (result.error) console.error(result.error.message);
  return result.status ?? 1;
}

function fail(message) {
  console.error(`worktree: ${message}`);
  process.exit(1);
}

function branchExists(branch) {
  return capture(["rev-parse", "--verify", "--quiet", `refs/heads/${branch}`]).status === 0;
}

function add(name, branch, base) {
  if (!/^[a-z][a-z0-9-]*$/.test(name ?? "")) fail("имя должно быть [a-z0-9-], например backend");
  const path = join(worktreesDir, name);
  if (existsSync(path)) fail(`worktree уже существует: ${path}`);
  mkdirSync(worktreesDir, { recursive: true });
  const args = branchExists(branch)
    ? ["worktree", "add", path, branch]
    : ["worktree", "add", "-b", branch, path, base ?? "HEAD"];
  console.log(`git ${args.join(" ")}`);
  const code = git(args);
  if (code !== 0) process.exit(code);
  console.log(`worktree: ${path} → ${branch}`);
}

function remove(name, force) {
  if (!/^[a-z][a-z0-9-]*$/.test(name ?? "")) fail("укажи имя worktree, например backend");
  const path = resolve(worktreesDir, name);
  if (!path.startsWith(worktreesDir + sep)) fail(`путь вне .worktrees: ${path}`);
  if (!existsSync(path)) fail(`worktree не найден: ${path}`);
  const args = ["worktree", "remove", ...(force ? ["--force"] : []), path];
  console.log(`git ${args.join(" ")}`);
  const code = git(args);
  if (code !== 0) process.exit(code);
}

function list() {
  const result = capture(["worktree", "list", "--porcelain"]);
  if (result.out) process.stdout.write(result.out);
  if (result.err) process.stderr.write(result.err);
  process.exit(result.status);
}

const [command, ...rest] = process.argv.slice(2);
switch (command) {
  case "add":
    add(rest[0], rest[1], rest[2]);
    break;
  case "remove":
    remove(rest[0], rest.includes("--force"));
    break;
  case "list":
    list();
    break;
  case "prune":
    process.exit(git(["worktree", "prune", "-v"]));
    break;
  default:
    console.log(
      [
        "Использование:",
        "  node scripts/team/worktree.mjs add <имя> <ветка> [база]",
        "  node scripts/team/worktree.mjs list",
        "  node scripts/team/worktree.mjs remove <имя> [--force]",
        "  node scripts/team/worktree.mjs prune",
        `Каталог: ${worktreesDir}`,
      ].join("\n"),
    );
    process.exit(command ? 1 : 0);
}
