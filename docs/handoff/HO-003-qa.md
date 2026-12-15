# Handoff: HO-003 — независимое QA/review задач HO-001 и HO-002

- **От**: orchestrator
- **Кому**: qa
- **Задача**: HO-003-qa
- **Ветка**: qa/review-001
- **Worktree**: .worktrees/qa
- **База**: feat/devteam @ HEAD на момент выдачи
- **Бюджет**: 90 000 токенов / 30 минут
- **Дедлайн**: эскалировать при 80% бюджета
- **Зависит от**: HO-001, HO-002 (ветки и отчёты агентов)

## Контекст

Ты — независимый ревьюер модуля 6. Агенты уже сдали две задачи в своих ветках:
`feat/alarm-hysteresis` (backend) и `feat/journal-filter` (frontend). Твоя задача — проверить
их по требованиям, diff, тестам, error paths, границам и регрессиям, а не переписать код.

Источники истины:
- брифы `docs/handoff/HO-001-backend.md`, `docs/handoff/HO-002-frontend.md`;
- отчёты `docs/handoff/HO-001-backend-result.md`, `HO-002-frontend-result.md`;
- `docs/qa.md` — матрица тестов, error paths, границы;
- `AGENTS.md`, `src/AGENTS.md`, `web/AGENTS.md`;
- diff: `git diff feat/devteam...feat/alarm-hysteresis` и `...feat/journal-filter`.

## Задача

1. Составить трассировку «требование → доказательство» по каждому брифу.
2. Прочитать diff целиком; отдельно проверить:
   - backend: формулу гистерезиса, кламп узкой полосы, выключение сигнализации, журнал/бузер
     только на переходах, отсутствие float/новых настроек, границы ±1 мкг/м³;
   - frontend: фильтр по `src`, пагинацию, пустые состояния, сохранение формата
     `N / 100000` без фильтра, CSV только отфильтрованных записей и имя файла, отсутствие
     дублирования логики, отсутствие `waitForTimeout`, консоль без ошибок.
3. Запустить проверки в своём worktree (detached checkout, ветку не менять):
   - `git switch --detach feat/alarm-hysteresis` → `node scripts/team/verify.mjs --c`;
   - `git switch --detach feat/journal-filter` → `node scripts/team/verify.mjs --web`;
   - вернуться на `qa/review-001`.
   В песочнице Windows e2e требует `danger-full-access`; при `EPERM` повтори с полным доступом.
4. Проверить, что новые тесты действительно падают без правки (мысленно по diff или
   локально через `git stash`/временный checkout — не коммить это).
5. Оформить два отчёта:
   - `docs/reviews/REV-001-alarm-hysteresis.md`;
   - `docs/reviews/REV-002-journal-filter.md`.
   Структура — `team/roles/qa/REPORT-TEMPLATE.md`. Вердикт: `approve` |
   `changes_requested` | `blocked`; дефекты — с severity, шагами, ожидаемо/фактически.
6. Если есть дефекты — перечислить минимальные исправления (файл/функция/тест). Не правь код
   сам: оркестратор вернёт задачу агенту, затем ты перепроверишь дефекты и регрессии.
7. После исправлений обновить отчёты (дата, что перепроверено, итоговый вердикт).

## Границы

- Можно менять: `docs/reviews/`, `docs/qa.md`, `docs/handoff/HO-003-qa-result.md`.
- Нельзя: `src/`, `web/`, `tests/`, `team/`, lock-файлы, чужие ветки/worktree.
- Нельзя: мерджить, пушить, `reset --hard`, ослаблять тесты.

## Критерии приёмки

- [ ] Оба отчёта существуют, содержат трассировку требований и доказательства.
- [ ] Проверки реально запущены; команды/результаты зафиксированы.
- [ ] Все найденные дефекты имеют severity и минимальный план исправления.
- [ ] Вердикт однозначный; при `approve` перечислены остаточные риски.
- [ ] `docs/handoff/HO-003-qa-result.md` заполнен.

## Как проверить

```powershell
git diff feat/devteam...feat/alarm-hysteresis --stat
git diff feat/devteam...feat/journal-filter --stat
node scripts/team/verify.mjs --c
node scripts/team/verify.mjs --web
```

## Формат отчёта

`docs/handoff/HO-003-qa-result.md` по `team/handoff/TEMPLATE.md`: что проверено, вердикты по
каждой задаче, найденные дефекты, что осталось за границами проверки, бюджет.
