# Деплой

## Прод: Vercel (статика + WebAssembly)

Прод — статический сайт: `web/index.html`, `web/emulator.js`, `web/style.css` и
`web/build/emu.wasm`. Сборка wasm идёт в GitHub Actions, на Vercel попадают только готовые
файлы — на build-образе Vercel не нужен C-тулчейн.

Схема:

```
PR → CI (lint, unit, e2e, security, docker, AI review) → merge в main
   → Deploy: Vercel: npm run build → build-healthz.mjs → vercel deploy ./web --prod
   → smoke: GET /healthz.json, проверка CSP и nosniff
```

### Первичная настройка

1. Создайте пустой проект на vercel.com (Framework Preset — **Other**, Build Command и
   Output Directory не важны: CLI деплоит готовую папку `web/`).
2. Привяжите проект локально и возьмите идентификаторы:

   ```bash
   npx vercel link --yes --project plotnomer-menu-emu
   cat .vercel/project.json   # orgId и projectId
   ```

3. Создайте токен: vercel.com/account/tokens.
4. Добавьте секреты в GitHub (см. `docs/ci.md`): `VERCEL_TOKEN`, `VERCEL_ORG_ID`,
   `VERCEL_PROJECT_ID`.
5. Сделайте push в `main` — job `Deploy: Vercel` задеплоит и напишет URL в summary.

Пока секреты не заданы, job пропускается с пометкой и не ломает пайплайн.

### Ручной деплой

```bash
npm run build
node scripts/build-healthz.mjs
mkdir -p deploy && cp -r web/. deploy/
npx vercel deploy ./deploy --prod --yes --token "$VERCEL_TOKEN"
```

### Откат

Vercel → Project → Deployments → выберите предыдущий успешный → **Promote to Production**.
Или передеплойте предыдущий коммит: `git revert` + PR.

## Docker (локально, TimeWeb Cloud, VPS)

Dockerfile двухстадийный: `debian:bookworm-slim` + clang/lld собирает wasm, рантайм —
`node:20-alpine`, непривилегированный пользователь, `HEALTHCHECK` на `/healthz`.

```bash
docker build -t plotnomer-menu-emu .
docker run --rm -p 8080:8080 plotnomer-menu-emu
curl -fsS http://localhost:8080/healthz
```

Или через compose (порт 8080, рестарт, healthcheck):

```bash
docker compose up --build -d
docker compose ps          # STATUS: healthy
docker compose logs -f
```

Для TimeWeb Cloud / VPS: соберите образ в CI (job `Docker`) и запустите ту же команду с
`HOST=0.0.0.0`, `PORT=8080`. Health-check приложения — `GET /healthz`, для платформы
достаточно 200 и `"status":"ok"`.

### Переменные окружения

| Переменная | По умолчанию | Назначение |
| --- | --- | --- |
| `PORT` | `8080` | порт |
| `HOST` | `127.0.0.1` | в контейнере — `0.0.0.0` |
| `LOG_REQUESTS` | выключено | `1` — JSON-лог каждого запроса в stdout |
| `GITHUB_SHA` | `dev` | версия коммита в `/healthz` |

## Проверка после деплоя

```bash
curl -fsS https://<прод>/healthz.json
curl -fsSI https://<прод>/ | grep -i content-security-policy
```

Ожидается `"status":"ok"`, версия из `package.json`, размер wasm > 0 и заголовки безопасности
(`docs/monitoring.md`).
