// Healthcheck контейнера: GET /healthz и проверка статуса.
const port = process.env.PORT ?? "8080";
const host = process.env.HOST === "0.0.0.0" || !process.env.HOST ? "127.0.0.1" : process.env.HOST;

try {
  const res = await fetch(`http://${host}:${port}/healthz`, {
    signal: AbortSignal.timeout(3000),
  });
  const body = await res.json();
  if (!res.ok || body.status !== "ok") {
    console.error(`healthz: ${res.status} ${JSON.stringify(body)}`);
    process.exit(1);
  }
  console.log(`healthz: ok, версия ${body.version}`);
} catch (err) {
  console.error(`healthz: ${err.message}`);
  process.exit(1);
}
