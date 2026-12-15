# Команда AI-разработки

Мини dev-team для проекта «Плотномер Прецизия»: оркестратор + backend + frontend + QA.
Исходная точка — `team/team.json` (роли, ветки, worktree, бюджеты, permissions), а правила
каждой роли — `team/roles/<role>/AGENTS.md`.

## Быстрый старт

```powershell
# 1. Базовая ветка и рабочие пространства
git switch -c feat/devteam
node scripts/team/worktree.mjs add backend feat/alarm-hysteresis feat/devteam
node scripts/team/worktree.mjs add frontend feat/journal-filter feat/devteam
node scripts/team/worktree.mjs add qa qa/review-001 feat/devteam
node scripts/team/worktree.mjs list

# 2. Промпт агенту собирается из handoff, а не пересказывается
node scripts/team/dispatch.mjs HO-001-backend

# 3. Проверка контура
node scripts/team/verify.mjs --c     # backend
node scripts/team/verify.mjs --web   # frontend
node scripts/team/verify.mjs --full  # интеграция

# 4. Фоновая петля /goal
node scripts/team/goal-loop.mjs --goal nightly --max-rounds 2 --budget-min 25

# 5. Артефакты и замер
node scripts/team/check-handoff.mjs
node scripts/team/measure.mjs --cwd-contains .worktrees/backend
```

## Файлы

| Что                      | Где                             |
| ------------------------ | ------------------------------- |
| Роли и правила           | `team/roles/<role>/AGENTS.md`   |
| Схема команды и лимиты   | `team/team.json`                |
| Шаблон и схема handoff   | `team/handoff/`                 |
| Конфиг петли /goal       | `team/goals/nightly.json`       |
| Брифы, отчёты, HITL      | `docs/handoff/`                 |
| QA-отчёты                | `docs/reviews/`                 |
| Схема команды для README | `docs/team.md`                  |
| Замеры                   | `docs/metrics/`                 |
| Скрипты команды          | `scripts/team/`                 |
| Ночной cron              | `.github/workflows/nightly.yml` |

## Лимиты и эскалация

Бюджеты и триггеры HITL — в `team/team.json` (`budgets`, `escalation`). Агент обязан
остановиться и оставить HITL-артефакт, если нужно выйти за границы, ослабить проверку или
бюджет исчерпан на 80–100%.

## Ограничение среды

В песочнице Windows `workspace-write` запрещены pipe-процессы: `clang`, `npm`-обёртки и
Playwright могут падать с `EPERM`/`spawn EPERM`. Для e2e и полного прогона нужен
`danger-full-access`; unit/lint работают без него (скрипты пишут вывод в файлы, а не в pipe).
