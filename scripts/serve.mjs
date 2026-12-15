// Простой статический сервер для web/ без зависимостей + health-check.
// node scripts/serve.mjs [порт]        (по умолчанию 8080)
// HOST=0.0.0.0 — слушать все интерфейсы (Docker); LOG_REQUESTS=1 — журнал запросов.
import { createServer } from "node:http";
import { readFile, stat } from "node:fs/promises";
import { extname, join, relative, resolve, sep } from "node:path";

const ROOT = resolve(import.meta.dirname, "..", "web");
const PKG = JSON.parse(await readFile(join(import.meta.dirname, "..", "package.json"), "utf8"));
const PORT = Number(process.argv[2] ?? process.env.PORT ?? 8080);
const HOST = process.env.HOST ?? "127.0.0.1";
const STARTED = Date.now();
const COMMIT = process.env.GITHUB_SHA ?? process.env.GIT_COMMIT ?? "dev";

const TYPES = {
  ".html": "text/html; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".json": "application/json; charset=utf-8",
  ".wasm": "application/wasm",
  ".png": "image/png",
  ".svg": "image/svg+xml",
};

// CSP разрешает wasm-компиляцию ('wasm-unsafe-eval'), но не eval и не сторонние скрипты.
const SECURITY_HEADERS = {
  "content-security-policy":
    "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self'; " +
    "img-src 'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none'; " +
    "frame-ancestors 'none'; form-action 'none'",
  "x-content-type-options": "nosniff",
  "x-frame-options": "DENY",
  "referrer-policy": "no-referrer",
  "permissions-policy": "camera=(), microphone=(), geolocation=(), payment=()",
  "cross-origin-opener-policy": "same-origin",
};

async function health() {
  let wasm = { ok: false, bytes: 0 };
  try {
    const info = await stat(join(ROOT, "build", "emu.wasm"));
    wasm = { ok: info.size > 0, bytes: info.size };
  } catch {
    /* файла нет — статус degraded */
  }
  return {
    status: wasm.ok ? "ok" : "degraded",
    service: PKG.name,
    version: PKG.version,
    commit: COMMIT,
    uptimeSec: Math.round((Date.now() - STARTED) / 1000),
    timestamp: new Date().toISOString(),
    checks: { wasm },
  };
}

function send(res, status, headers, body, method) {
  res.writeHead(status, headers);
  if (method === "HEAD") {
    res.end();
  } else {
    res.end(body);
  }
}

const server = createServer(async (req, res) => {
  const started = Date.now();
  const method = req.method ?? "GET";
  const url = new URL(req.url ?? "/", "http://localhost");
  let path;
  try {
    path = decodeURIComponent(url.pathname).replaceAll("\\", "/");
  } catch {
    res.writeHead(400).end("bad request");
    return;
  }

  const logDone = (status) => {
    if (process.env.LOG_REQUESTS === "1") {
      console.log(
        JSON.stringify({
          time: new Date().toISOString(),
          method,
          path,
          status,
          ms: Date.now() - started,
        }),
      );
    }
  };

  // Health-check: динамический (контейнер) и статический (Vercel) один и тот же путь.
  if (path === "/healthz" || path === "/healthz.json") {
    const body = await health();
    const payload = JSON.stringify(body);
    send(
      res,
      body.status === "ok" ? 200 : 503,
      {
        ...SECURITY_HEADERS,
        "content-type": TYPES[".json"],
        "cache-control": "no-store",
      },
      payload,
      method,
    );
    logDone(body.status === "ok" ? 200 : 503);
    return;
  }

  if (path === "/readyz") {
    const ok = (await health()).status === "ok";
    send(
      res,
      ok ? 200 : 503,
      { "content-type": "text/plain; charset=utf-8", "cache-control": "no-store" },
      ok ? "ready" : "not ready",
      method,
    );
    logDone(ok ? 200 : 503);
    return;
  }

  if (path.endsWith("/")) path += "index.html";
  const file = join(ROOT, path);
  const local = relative(ROOT, file);
  if (local === ".." || local.startsWith(`..${sep}`)) {
    send(res, 403, { "content-type": "text/plain; charset=utf-8" }, "forbidden", method);
    logDone(403);
    return;
  }

  try {
    const body = await readFile(file);
    send(
      res,
      200,
      {
        ...SECURITY_HEADERS,
        "content-type": TYPES[extname(file)] ?? "application/octet-stream",
        "cache-control": "no-store",
      },
      body,
      method,
    );
    logDone(200);
  } catch {
    send(res, 404, { "content-type": "text/plain; charset=utf-8" }, "not found", method);
    logDone(404);
  }
});

server.listen(PORT, HOST, () => {
  console.log(`Эмулятор: http://${HOST === "0.0.0.0" ? "localhost" : HOST}:${PORT}/`);
});
