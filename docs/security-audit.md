# Security-аудит

Дата: 2026-12-15. Версия приложения: 0.1.0. Область: веб-эмулятор (HTML/JS/WebAssembly),
C-ядро, скрипты сборки, GitHub Actions, Docker, зависимости.

## 1. Аудит зависимостей

| Проверка | До | После |
| --- | --- | --- |
| `npm audit` (все) | 3 critical (dev-only) | **0** |
| `npm audit --omit=dev` | 0 | **0** |
| Прод-зависимости | нет (только `devDependencies`) | нет |

Изначально: `cross-spawn@7.0.6` (CVE-2026-137199 и др., command injection в Windows при
запуске `.bat`/`.cmd`) тянулся через `eslint`. Исправлено overrides в `package.json`:
`cross-spawn: ^7.1.1` → в lock-файле `7.1.2`. `@eslint-community/eslint-utils`/`eslint`
числились уязвимыми только из-за этой транзитивной цепочки и после обновления ушли.

Команды воспроизведения:

```bash
npm audit
npm audit --omit=dev
npm ls cross-spawn
```

Примечание: уязвимости были только в dev-инструментах (линтер), в браузер не попадают.
Прод — статические файлы, runtime-зависимостей npm нет.

## 2. Секреты

- `.env`, `.env.*` в `.gitignore`, секретов в репозитории нет.
- Ключи DeepSeek/Vercel живут только в GitHub Secrets, в код и логи не печатаются
  (`ai-review.mjs` использует `env`, не `echo`).
- CI: `gitleaks-action` на каждый PR (full history, `fetch-depth: 0`).
- Токены в командах деплоя передаются аргументом `--token "$VERCEL_TOKEN"`; GitHub маскирует
  значения секретов в логах.
- Локальная проверка: `gitleaks detect --source . --redact`.

## 3. OWASP Top 10 (2021)

| Категория | Что проверено | Статус |
| --- | --- | --- |
| A01 Broken Access Control | нет аккаунтов/ролей; статический сайт; в локальном сервере path traversal закрыт (`relative` + проверка `..`), листинга каталогов нет | ок / N/A |
| A02 Cryptographic Failures | HTTPS на Vercel; секретов и ключей в клиенте нет; CRC16 в протоколе — целостность, не криптография | ок |
| A03 Injection | нет `innerHTML`/`insertAdjacentHTML`/`eval`/`new Function`; DOM только через `textContent`; CSP без `unsafe-eval` (только `wasm-unsafe-eval`); кадры RS-485 валидируются по SOF/VER/LEN/CRC/адресу/SEQ; payload не выходит за границы | ок |
| A04 Insecure Design | эмулятор без серверной логики; данные датчика считаются недоверенными, инжекция сбоев покрыта тестами; ввод плотности/температуры/батареи ограничен в UI | ок |
| A05 Security Misconfiguration | CSP, `X-Content-Type-Options`, `X-Frame-Options: DENY`, `Referrer-Policy`, `Permissions-Policy`, `COOP`; Docker — non-root + healthcheck; debug-режимов нет | ок |
| A06 Vulnerable Components | см. п.1, 0 уязвимостей; lock-файл, `npm ci`; Dependabot (`.github/dependabot.yml`) | ок |
| A07 Auth Failures | нет аутентификации/сессий/куки — публичная демонстрация без состояния | N/A |
| A08 Integrity Failures | wasm собирается из исходников в CI; артефакты не коммитятся; lock-файл; сторонние CDN отсутствуют | ок |
| A09 Logging & Monitoring | `/healthz`, `/readyz`, JSON-логи запросов, UptimeRobot, smoke-check деплоя, артефакты CI | ок |
| A10 SSRF | приложение не делает исходящих HTTP-запросов; `connect-src 'self'`; сервер отдаёт только файлы из `web/` | ок |

## 4. Память и границы (C-ядро)

- Нет libc и динамической памяти: только фиксированные буферы и стек.
- `proto_decode` проверяет минимальную длину, SOF, VER, LEN ≤ `PROTO_MAX_PAYLOAD`, точное
  совпадение длины и CRC до копирования payload.
- `fmt_fixed`/`fmt_density` ограничены `FMT_BUF_SIZE`, проверены на `INT32_MIN`, отрицательные
  значения, округление `0.499/0.5/999.5` кг/м³ ↔ г/см³.
- Unit-тесты собираются с ASan + UBSan (`-fno-sanitize-recover=all`), падение санитайзера
  валит CI.
- Остаточный риск: нет фаззинга протокола; покрытие считается в CI (gcovr), порог пока не
  зафиксирован.

## 5. CI/CD и supply chain

- Workflow `pull_request` (не `pull_request_target`), минимальные `permissions`.
- В `run:` не подставляются заголовки/имена веток из PR; diff анализируется как данные.
- AI-ревьюер не исполняет код PR и не имеет доступа к секретам на форках.
- Действия Actions подключены по тегам (`actions/checkout@v4` и т.п.) — для банка/прода
  стоит закрепить по commit SHA (остаточный риск).

## 6. Остаточные риски и решения

| Риск | Решение |
| --- | --- |
| Публичная демонстрация без аутентификации | по дизайну: это эмулятор, персональных данных нет |
| `/healthz.json` на Vercel статический | динамический health есть в Docker-варианте; статика проверяет доступность и wasm |
| Нет rate limiting | статический хостинг/Vercel edge; для VPS — Caddy/nginx при выкате |
| Нет Sentry | логи консоли + CI; при необходимости добавить |
| Actions по тегам | закрепить SHA перед жёстким продом |

## 7. Итог

- Критичных и высоких находок в коде не осталось.
- Зависимости: 0 уязвимостей (в т.ч. dev), прод-зависимостей нет.
- Заголовки безопасности и CSP включены и проверяются в CI после деплоя.
- Секреты не в репозитории; gitleaks в пайплайне.
