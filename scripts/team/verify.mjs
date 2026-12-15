#!/usr/bin/env node
// Единая проверка для агентов. Сам находит C-тулчейн на Windows и запускает нужный контур.
//   node scripts/team/verify.mjs --c      # C: lint:c + unit
//   node scripts/team/verify.mjs --web    # JS: lint:js + e2e
//   node scripts/team/verify.mjs --full   # всё: npm run verify
//   node scripts/team/verify.mjs --c --filter alarm
import { existsSync, readdirSync, readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { spawnSync } from "node:child_process";

const root = resolve(import.meta.dirname, "../..");
const argv = process.argv.slice(2);
const mode = argv.includes("--web") ? "web" : argv.includes("--c") ? "c" : "full";
const filterIndex = argv.indexOf("--filter");
const filter = filterIndex >= 0 ? argv[filterIndex + 1] : null;

function toolchainEnv() {
  const env = { ...process.env };
  if (process.platform !== "win32") return env;
  const local = join(root, "team/toolchain.local.json");
  if (existsSync(local)) {
    try {
      Object.assign(env, JSON.parse(readFileSync(local, "utf8")));
    } catch (error) {
      console.error(`verify: не удалось прочитать ${local}: ${error.message}`);
    }
  }
  if (env.UNIT_CC && existsSync(env.UNIT_CC)) return env;

  const candidates = [];
  if (process.env.TEAM_TOOLS_DIR) candidates.push(process.env.TEAM_TOOLS_DIR);
  let current = root;
  for (;;) {
    candidates.push(join(current, "build", "tools"));
    candidates.push(join(current, "oled-menu-emu", "build", "tools"));
    const parent = dirname(current);
    if (parent === current) break;
    current = parent;
  }
  for (const dir of candidates) {
    if (!existsSync(dir)) continue;
    const entries = readdirSync(dir);
    const llvm = entries.find((name) => name.startsWith("llvm-mingw-"));
    const zig = entries.find((name) => name.startsWith("zig-"));
    if (!llvm || !zig) continue;
    const bin = join(dir, llvm, "bin");
    env.UNIT_CC = join(bin, "clang.exe");
    env.C_CLANG = env.UNIT_CC;
    env.C_CLANG_FORMAT = join(bin, "clang-format.exe");
    env.ZIG_EXE = join(dir, zig, "zig.exe");
    break;
  }
  return env;
}

const env = toolchainEnv();
if (process.platform === "win32") {
  if (env.UNIT_CC) console.log(`verify: toolchain ${dirname(env.UNIT_CC)}`);
  else
    console.error(
      "verify: C-тулчейн не найден; задай team/toolchain.local.json или TEAM_TOOLS_DIR",
    );
}

function npm(args) {
  console.log(`\n$ npm ${args.join(" ")}`);
  const command = process.platform === "win32" ? "npm.cmd" : "npm";
  const result = spawnSync(command, args, {
    cwd: root,
    env,
    stdio: "inherit",
    shell: process.platform === "win32",
  });
  if (result.error) console.error(result.error.message);
  return result.status ?? 1;
}

function runC() {
  let code = npm(["run", "lint:c"]);
  if (code !== 0) return code;
  code = npm(filter ? ["test", "--", filter] : ["test"]);
  return code;
}

function runWeb() {
  let code = npm(["run", "lint:js"]);
  if (code !== 0) return code;
  code = npm(["run", "test:e2e"]);
  return code;
}

let code;
if (mode === "c") code = runC();
else if (mode === "web") code = runWeb();
else code = npm(["run", "verify"]);

if (code === 0) console.log(`\nverify: ${mode} ok`);
else console.error(`\nverify: ${mode} FAILED (${code})`);
process.exit(code);
