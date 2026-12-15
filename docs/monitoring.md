# Мониторинг и эксплуатация

## Health check

Два эндпоинта с одинаковым смыслом:

- `GET /healthz` (и `/healthz.json`) — JSON, `200` при `"status":"ok"`, `503` при `degraded`
  (нет `web/build/emu.wasm` или он пустой).
- `GET /readyz` — текстовый `ready` / `not ready` для платформ, которым нужен простой probe.

Пример ответа:

```json
{
  "status": "ok",
  "service": "plotnomer-menu-emu",
  "version": "0.1.0",
  "commit": "abc1234",
  "uptimeSec": 3600,
  "timestamp": "2026-12-15T08:00:00.000Z",
  "checks": { "wasm": { "ok": true, "bytes": 46888 } }
}
```

- В контейнере `/healthz` динамический (uptime, проверка wasm) + `HEALTHCHECK` в Dockerfile.
- На Vercel — статический `web/healthz.json`, его генерирует `scripts/build-healthz.mjs` в CI
  перед деплоем. Для статики это проверка «сайт и wasm доступны», а не процесса Node.

CI после деплоя сам дергает `/healthz.json` и проверяет `status=ok`, CSP и `nosniff`; красный
`Deploy` означает, что прод не прошёл smoke-тест.

## Внешний монитор (UptimeRobot, бесплатный)

Базовый мониторинг уже включён: workflow `.github/workflows/uptime.yml` каждые 15 минут
проверяет `/healthz.json`, страницу и CSP; падение job видно в GitHub Notifications и
на бейдже README.

Дополнительно можно поставить внешний монитор:

1. uptimerobot.com → **Add New Monitor** → HTTP(s).
2. URL: `https://<прод>/healthz.json`, interval 5 минут.
3. **Alert contacts** — email/Telegram.
4. Дополнительно: keyword monitor, keyword `"status":"ok"` (тогда тревога не только на код
   ответа, но и на содержимое).
5. В README положите ссылку на статус-страницу UptimeRobot, если включите публичную.

Альтернативы: Better Stack / Healthchecks.io — принцип тот же (HTTP + keyword).

## Логи

- **Vercel**: Project → Logs (runtime/edge) и Deployments → Build Logs.
- **Docker**: `docker logs -f plotnomer-menu-emu`; с `LOG_REQUESTS=1` каждая строка — JSON
  `{time, method, path, status, ms}`.
- **GitHub Actions**: логи job'ов + артефакты `security-reports`, `playwright-report`.

## Runbook: прод недоступен

1. `curl -i https://<прод>/healthz.json` — код и тело.
2. Vercel → Deployments: последний деплой зелёный? Если нет — Promote предыдущего.
3. Если healthz `degraded` — в артефакте деплоя проверить, что `web/build/emu.wasm` собран
   (`npm run build` в job был успешным).
4. Если 200, но страница не работает — DevTools → Console: CSP или загрузка wasm
   (`application/wasm`, `script-src 'wasm-unsafe-eval'`).
5. Для Docker: `docker compose ps`, `docker inspect --format '{{.State.Health.Status}}'`,
   `docker compose up --build -d` для пересборки.

## Что стоит добавить при росте

- Sentry (или аналог) для JS-ошибок в браузере — сейчас ошибки видны только в консоли.
- Алерты на падение CI/деплоя в Telegram через `slackapi/slack-github-action` или webhook.
- Платный UptimeRobot для 1-минутного интервала и SMS.
