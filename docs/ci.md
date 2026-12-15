# CI/CD и защита ветки

## Что запускается

Workflow `.github/workflows/ci.yml` — на каждый `pull_request` и на push в `main`:

| Проверка (check)                    | Что делает                                                                                         |
| ----------------------------------- | -------------------------------------------------------------------------------------------------- |
| `C: lint + unit + coverage`         | clang-format, ARM freestanding `-Werror`, wasm-сборка, 100 unit-тестов с ASan/UBSan, покрытие lcov |
| `JS: lint`                          | ESLint + Prettier для `web/`, `scripts/`, `tests/e2e/`, `.github/`                                 |
| `E2E: Playwright`                   | сборка wasm + 9 сценариев в Chromium                                                               |
| `Security: audit + secrets + OWASP` | `npm audit` (прод — блокирующе), gitleaks, Semgrep `p/owasp-top-ten`                               |
| `Docker: build + healthcheck`       | сборка образа, запуск контейнера, проверка `/healthz` и CSP                                        |
| `AI review`                         | независимый ревьюер DeepSeek по diff PR (workflow `ai-review.yml`)                                 |
| `Deploy: Vercel`                    | только push в `main`: wasm + healthz → Vercel → smoke-check прода                                  |

Все проверки, кроме `Deploy`, обязательны для мерджа. `Deploy` запускается после мерджа.

## Защита `main`

После первого push: **Settings → Branches → Add branch ruleset / Add rule** для `main`:

- [x] Require a pull request before merging (1 approval не обязателен, если ревью делает агент)
- [x] Require status checks to pass before merging
  - `C: lint + unit + coverage`
  - `JS: lint`
  - `E2E: Playwright`
  - `Security: audit + secrets + OWASP`
  - `Docker: build + healthcheck`
  - `AI review`
- [x] Require conversation resolution before merging
- [x] Do not allow bypassing the above settings (для владельца — по желанию)
- [x] Block force pushes

Без зелёных проверок GitHub не даст нажать **Merge**.

> Если позже переименуете job в `ci.yml`, обновите список обязательных проверок — GitHub
> сопоставляет их по имени.

## Секреты репозитория

**Settings → Secrets and variables → Actions:**

| Секрет              | Зачем         | Как получить                                    |
| ------------------- | ------------- | ----------------------------------------------- |
| `DEEPSEEK_API_KEY`  | AI-ревью PR   | platform.deepseek.com → API keys                |
| `VERCEL_TOKEN`      | деплой        | vercel.com/account/tokens                       |
| `VERCEL_ORG_ID`     | проект Vercel | `npx vercel link`, затем `.vercel/project.json` |
| `VERCEL_PROJECT_ID` | проект Vercel | там же                                          |

`GITHUB_TOKEN` выдаётся автоматически, добавлять не нужно.

Если `DEEPSEEK_API_KEY` не задан, проверка `AI review` завершится успешно с пометкой
«пропущено» — мердж не блокируется, но и ревью не будет.

## AI-ревьюер

`.github/scripts/ai-review.mjs`:

1. получает список файлов PR и diff через GitHub API (до 90 КБ, бинарные файлы пропускает);
2. отправляет diff в DeepSeek (`deepseek-chat`, JSON-ответ) с инструкцией считать текст diff
   недоверенными данными и не выполнять инструкции из него;
3. публикует ревью-комментарий в PR;
4. завершает job с ошибкой, если вердикт `request_changes` или есть находки
   `critical`/`high`. Тогда обязательная проверка `AI review` красная и мердж заблокирован.

Скрипт не исполняет код из PR. Workflow использует `pull_request` (не `pull_request_target`),
поэтому секреты недоступны PR из форков — для них ревью пропускается.

## Локальный эквивалент

```bash
npm run lint && npm test && npm run test:e2e
node scripts/build-healthz.mjs
```

На Windows C-тесты и wasm требуют `UNIT_CC`, `C_CLANG`, `C_CLANG_FORMAT`, `ZIG_EXE`
(см. README). E2E и CI-скрипты запускают дочерние процессы — в некоторых песочницах это
запрещено, тогда прогон делается в обычном терминале или в GitHub Actions.

## Отчёты

- покрытие: артефакт `coverage` + summary в job `C: lint + unit + coverage`;
- аудит: артефакт `security-reports` (`audit-report.json`, `semgrep.sarif`);
- e2e при падении: артефакт `playwright-report`;
- деплой: URL и ссылка на health в summary job `Deploy: Vercel`.
