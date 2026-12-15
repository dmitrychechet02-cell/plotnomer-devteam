# Handoff: BENCH-solo — baseline «один агент» (без команды)

- **От**: orchestrator
- **Кому**: bench-solo (один универсальный агент)
- **Ветка**: bench/solo
- **Worktree**: .worktrees/solo
- **База**: feat/devteam @ e53a689
- **Бюджет**: 200 000 токенов / 90 минут
- **Зависит от**: нет

## Контекст

Это контрольный прогон для замера «один агент vs команда». Ты делаешь **обе** задачи
последовательно, в одной ветке и одном рабочем пространстве, без передачи контекста другим
агентам и без независимого QA. В конце — self-review по чек-листу модуля 6.

Правила те же, что у backend/frontend, плюс:
- нельзя читать `docs/handoff/*-result.md` и `docs/reviews/` (их ещё нет на базе);
- нельзя создавать worktrees, звать субагентов, пушить, мерджить;
- e2e в песочнице может падать с `spawn EPERM` — не чини песочницу: зафиксируй ограничение,
  продолжи работу, оркестратор прогонит e2e отдельно;
- бюджет 90 минут; на 80% — предупреди в отчёте.

## Задача

1. Прочитать `AGENTS.md`, `src/AGENTS.md`, `web/AGENTS.md`, `tests/e2e/AGENTS.md`,
   `docs/qa.md`, `docs/handoff/HO-001-backend.md`, `docs/handoff/HO-002-frontend.md`.
2. Выполнить **HO-001** (гистерезис тревоги: `src/app/app.c`, `tests/unit/test_app.c`,
   `docs/qa.md`) и **HO-002** (журнал: `web/`, `tests/e2e/`) последовательно, каждую — по
   её критериям приёмки.
3. Проверки: `node scripts/team/verify.mjs --c` и `--web` (e2e — с оговоркой выше).
   Полный `node scripts/team/verify.mjs --full` — если получится.
4. Коммиты Conventional Commits на русском (можно два: `fix(alarm): ...` и
   `feat(journal): ...`).
5. Self-review: заполнить `docs/handoff/BENCH-solo-result.md` по шаблону
   `team/handoff/TEMPLATE.md`, добавив раздел «Self-review по чек-листу модуля 6»:
   требования → доказательства, найденные самостоятельно дефекты, что не проверено.

## Границы

- Можно: `src/app/`, `tests/unit/`, `web/`, `tests/e2e/`, `docs/qa.md`, свой отчёт.
- Нельзя: `team/`, `scripts/`, `.github/`, lock-файлы, чужие worktree, секреты.
- Нельзя: ослаблять тесты, отключать `-Werror`, пропускать проверки.

## Критерии приёмки

- [ ] Обе задачи реализованы, существующие тесты зелёные.
- [ ] Новые unit/e2e покрывают требования HO-001 и HO-002.
- [ ] `verify --c` зелёный; `verify --web` — зелёный или зафиксирован EPERM-блокер.
- [ ] Отчёт `docs/handoff/BENCH-solo-result.md` заполнен и закоммичен.
- [ ] Нет выхода за границы и ослабления проверок.

## Как проверить

```powershell
node scripts/team/verify.mjs --c
node scripts/team/verify.mjs --web
npm run lint
```

## Формат отчёта

Как обычно: «Сделано», «Файлы», «Проверки», «Решения», «Риски», «Бюджет» + self-review.
