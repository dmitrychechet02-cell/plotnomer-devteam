// Собрать web/healthz.json для статического деплоя (Vercel).
// Динамический /healthz в scripts/serve.mjs отдаёт тот же формат для контейнера.
import { readFile, stat, writeFile } from "node:fs/promises";
import { join } from "node:path";

const root = join(import.meta.dirname, "..");
const pkg = JSON.parse(await readFile(join(root, "package.json"), "utf8"));
const commit = process.env.GITHUB_SHA ?? process.env.GIT_COMMIT ?? "dev";

let wasm = { ok: false, bytes: 0 };
try {
  const info = await stat(join(root, "web", "build", "emu.wasm"));
  wasm = { ok: info.size > 0, bytes: info.size };
} catch {
  /* сборки wasm нет — healthz будет degraded */
}

const body = {
  status: wasm.ok ? "ok" : "degraded",
  service: pkg.name,
  version: pkg.version,
  commit,
  timestamp: new Date().toISOString(),
  checks: { wasm },
};

const out = join(root, "web", "healthz.json");
await writeFile(out, `${JSON.stringify(body, null, 2)}\n`, "utf8");
console.log(`healthz.json: ${body.status}, wasm ${wasm.bytes} байт → ${out}`);
if (!wasm.ok) {
  process.exitCode = 1;
}
