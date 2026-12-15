# Мульти-агентная DevOps-команда

Как устроена AI-команда проекта «Плотномер Прецизия»: роли, изоляция рабочих пространств,
передача контекста через handoff, QA-гейт модуля 6, лимиты/permissions и фоновые петли.

Источник истины по составу, веткам и бюджетам — `team/team.json`. Правила ролей —
`team/roles/<role>/AGENTS.md`.

## 1. Состав команды

| Роль             | Агент        | Worktree            | Ветка                 | Задача / зона                     | Бюджет           |
| ---------------- | ------------ | ------------------- | --------------------- | --------------------------------- | ---------------- |
| **Оркестратор**  | `lead`       | `.` (основной)      | `feat/devteam`        | декомпозиция, handoff, интеграция | 250k ток. / —    |
| **Backend**      | `backend`    | `.worktrees/backend` | `feat/alarm-hysteresis` | C-ядро: тревоги, тесты          | 120k / 45 мин    |
| **Frontend**     | `frontend`   | `.worktrees/frontend` | `feat/journal-filter` | веб-эмулятор: журнал, CSV, e2e  | 120k / 45 мин    |
| **QA / Review**  | `qa`         | `.worktrees/qa`     | `qa/review-001`       | независимое ревью модуля 6        | 90k / 30 мин     |
| **Baseline**     | `bench-solo` | `.worktrees/solo`   | `bench/solo`          | замер «один агент»                | 200k / 90 мин    |

```mermaid
flowchart LR
  H[Человек / HITL] <--> O[Оркестратор<br/>lead]
  O -->|"HO-001 + worktree backend"| B[Backend<br/>C-ядро]
  O -->|"HO-002 + worktree frontend"| F[Frontend<br/>веб-эмулятор]
  B -->|"commit + HO-001-result"| Q[QA / Review<br/>модуль 6]
  F -->|"commit + HO-002-result"| Q
  Q -->|"approve / changes_requested"| O
  O -->|"merge после approve"| M[(feat/devteam)]
  M -->|"verify + handoff-check"| C[Фоновая петля /goal]
  C --> N[Cron 03:17 UTC<br/>nightly.yml]
```

Без Mermaid:

```
Человек ⇄ Оркестратор ──HO-001──▶ Backend  ─┐
                    └──HO-002──▶ Frontend ─┴─▶ QA (модуль 6) ──approve──▶ Оркестратор
                                                                  └─changes_requested─▶ агент
Оркестратор ──merge──▶ feat/devteam ──▶ goal-loop ──▶ nightly cron
```

## 2. Изоляция сред: git worktrees

Каждый агент получает отдельный каталог и ветку; файлы задач не пересекаются, мердж — только
после QA. Worktree создаются скриптом, а не вручную:

```powershell
node scripts/team/worktree.mjs add backend feat/alarm-hysteresis feat/devteam
node scripts/team/worktree.mjs add frontend feat/journal-filter feat/devteam
node scripts/team/worktree.mjs add qa qa/review-001 feat/devteam
node scripts/team/worktree.mjs list
```

Снимок фактического состояния зафиксирован в `docs/handoff/environment.md`. Каталог
`.worktrees/` в `.gitignore`: рабочие пространства не попадают в коммиты. QA проверяет ветку
в своём worktree через `git switch --detach <ветка>`, не меняя ветку агента.

## 3. Передача контекста: handoff-артефакты

Контекст не пересказывается в промпте: агент получает файл и обязан прочитать его целиком.
Шаблон — `team/handoff/TEMPLATE.md`, схема — `team/handoff/schema.json`.

| Артефакт                     | От → Кому            | Что внутри                                                 |
| ---------------------------- | -------------------- | ---------------------------------------------------------- |
| `HO-001-backend.md`          | orchestrator → backend | контекст, требования, границы, критерии, проверка, бюджет |
| `HO-002-frontend.md`         | orchestrator → frontend | то же + ссылка на семантику событий HO-001              |
| `HO-001-backend-result.md`   | backend → qa/orchestrator | что сделано, файлы, проверки, решения, риски          |
| `HO-002-frontend-result.md`  | frontend → qa/orchestrator | то же                                                  |
| `HO-003-qa.md`               | orchestrator → qa    | что и как проверять, вердикты, формат отчёта               |
| `REV-001/002-*.md`           | qa → orchestrator    | трассировка требований, дефекты, вердикт                   |
| `HO-003-qa-result.md`        | qa → orchestrator    | итог ревью и остаточные риски                              |

Промпт для запуска агента собирается из роли и handoff:

```powershell
node scripts/team/dispatch.mjs HO-001-backend
```

Проверка полноты артефактов (используется в ночной петле):

```powershell
node scripts/team/check-handoff.mjs
```

## 4. QA/review по модулю 6

Результат каждого агента проходит независимое ревью до мерджа. Гейт: вердикт `approve` в
`docs/reviews/REV-*.md` **и** зелёный полный `verify`.

QA проверяет:

1. **Трассировку требований** — каждое требование handoff сопоставлено с тестом/файлом.
2. **Diff** — выход за границы, ослабление тестов, магические числа без тестов, дублирование
   логики, секреты, lock-файлы.
3. **Тесты и error paths** — happy path, границы, ошибки; новые тесты падали бы без правки.
4. **Регрессии** — существующие unit/e2e зелёные, формат `journal-summary` и т.п. сохранён.
5. **Безопасность и правила** — нет секретов/зависимостей, `-Werror` не отключён.
6. **Вердикт** — `approve` / `changes_requested` / `blocked` + минимальный план исправлений.

`changes_requested` возвращается агенту через оркестратора; после исправления QA перепроверяет
дефекты и регрессии и обновляет отчёт.

## 5. Лимиты, permissions и эскалация

| Роль          | Можно писать                                        | Git                                   | Запрещено                                      |
| ------------- | --------------------------------------------------- | ------------------------------------- | ---------------------------------------------- |
| Оркестратор   | `team/`, `scripts/team/`, `docs/`, `.github/`       | branch, worktree, commit, merge       | push, force, reset --hard, секреты             |
| Backend       | `src/app/`, `tests/unit/`, свой отчёт               | commit                                | push, merge, `web/`, `tests/e2e/`, lock        |
| Frontend      | `web/`, `tests/e2e/`, свой отчёт                    | commit                                | push, merge, `src/`, lock, новые зависимости   |
| QA            | `docs/reviews/`, `docs/qa.md`, свой отчёт           | commit, checkout --detach             | правка кода/тестов, merge, push                 |

Бюджеты: задача — 120k токенов / 45 минут, QA — 90k / 30 минут, оркестратор — 250k. На 80%
агент предупреждает в отчёте, на 100% — останавливается и оставляет HITL. Триггеры: изменение
API вне границ, две неудачные попытки подряд, ослабление проверок, необходимость push/секретов.

Замер токенов — только по логам DSH (`scripts/team/measure.mjs`), не «на глаз». Бюджет
проверяется `node scripts/team/budget.mjs --role <role> --cwd .`: 80% — WARN, 100% — FAIL
(код 1). Harness не обрывает сессию автоматически, поэтому перерасход фиксируется
пост-фактум в `docs/metrics/budget-check.txt` и разбирается как process-finding.

## 6. Фоновый workflow: петля /goal и cron

**Петля `/goal`** (`scripts/team/goal-loop.mjs`, конфиг `team/goals/nightly.json`) повторяет
шаги цели, пока они не зелёные или не исчерпан бюджет:

```powershell
node scripts/team/goal-loop.mjs --goal nightly --max-rounds 2 --budget-min 25
```

Семантика: шаги `full-verify` и `handoff-check`; каждый раунд пишется в
`build/goal-loop/<goal>-<stamp>.jsonl`, итог — в `*-summary.json`. Если цель не достигнута —
создаётся HITL-артефакт `build/goal-loop/HITL-nightly-green.md` и код выхода 2 (бюджет) или 1
(красный шаг). Петля не «чинит» код: между раундами причину устраняет дежурный агент; в CI
достаточно одного раунда.

**Cron** (`.github/workflows/nightly.yml`) запускается каждый день в 03:17 UTC и по
`workflow_dispatch`: гоняет ту же петлю, выгружает артефакты и открывает/обновляет issue при
падении. Это «фоновая» часть: человек не инициирует прогон.

## 7. Замер «один агент vs команда»

Методика и результаты — `docs/metrics/README.md`. Кратко:

- **Команда**: backend и frontend работают параллельно в отдельных worktrees, затем QA.
- **Один агент**: тот же объём работ (обе задачи) последовательно в одном worktree
  `bench/solo`, без независимого QA (self-review по чек-листу).
- **Результат этого прогона**: команда — 7,1 мин до кода / 14,7 мин с QA, 514 221 токен;
  один агент — 6,4 мин, 237 693 токена. Параллельная фаза команды выигрывает у суммы двух
  агентов (7,1 против 11,3 мин), но на двух маленьких задачах один агент дешевле; подробно и
  с ограничениями — `docs/metrics/README.md`.
- **Время** — от запуска агента(ов) до зелёных проверок и отчёта, по фактическим отметкам.
- **Токены** — `uncachedInputTokens + outputTokens` из `tokenUsage.totals` сессии DSH; cache
  read показывается отдельно. Считаются сессии агентов, оркестратор — отдельной строкой.
- Ограничения: один и тот же проект/модель; задачи небольшие; фоновые процессы машины не
  учитываются. Цифры — замер, а не бенчмарк на все случаи.

## 8. Воспроизведение

```powershell
npm ci
npm run verify                 # локальный полный контур
node scripts/team/check-handoff.mjs
node scripts/team/goal-loop.mjs --goal nightly --max-rounds 1 --budget-min 25
node scripts/team/measure.mjs --cwd-contains .worktrees/backend --since 2026-12-15T00:00:00Z
```

На Windows C-тулчейн ищется в `team/toolchain.local.json`, `TEAM_TOOLS_DIR`, `build/tools/`
или в соседнем `oled-menu-emu/build/tools/`. В песочнице `workspace-write` unit/lint работают
(вывод пишется в файлы), а e2e требует `danger-full-access` из-за pipe-процессов Playwright.

## 9. Ограничения

- Замер опирается на кэш сессий DSH (`session_projcache`) — это инструмент конкретного
  harness; для другого раннера нужен свой адаптер.
- Задачи небольшие и разного объёма: backend меньше frontend по файлам, поэтому параллельный
  выигрыш ограничен самой длинной задачей.
- QA проверяет дифф и тесты, но не заменяет ручное тестирование на железе.
- Фоновая петля в CI делает один раунд; автономное «лечение» между раундами — за дежурным
  агентом/человеком.
