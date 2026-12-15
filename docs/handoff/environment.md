# Окружение мульти-агентного прогона

- **Дата**: 2026-12-15, Europe/Moscow
- **База**: `feat/devteam` @ `e53a689` (каркас команды)
- **Хост**: Windows 11, Node 22, LLVM-MinGW (unit/ASan) + Zig (wasm), Playwright 1.56
- **DSH**: профиль `desktop`, песочница `workspace-write`, approval `ask`

## Worktrees и ветки

| Worktree            | Ветка                 | HEAD       | Роль          | Задача                         |
| ------------------- | --------------------- | ---------- | ------------- | ------------------------------ |
| `.`                 | `feat/devteam`        | `e53a689`  | orchestrator  | каркас, интеграция, замеры     |
| `.worktrees/backend` | `feat/alarm-hysteresis` | `4c00f2d` | backend       | HO-001: гистерезис тревоги     |
| `.worktrees/frontend` | `feat/journal-filter` | `9938427` | frontend      | HO-002: журнал/CSV             |
| `.worktrees/qa`     | `qa/review-001`       | `e53a689`  | qa            | HO-003: ревью двух задач       |
| `.worktrees/solo`   | `bench/solo`          | `e53a689`  | bench-solo    | baseline «один агент»          |

HEAD'ы зафиксированы на момент выдачи задач; после QA/мерджа `feat/devteam` уйдёт вперёд.

## Команды создания

```powershell
node scripts/team/worktree.mjs add backend feat/alarm-hysteresis feat/devteam
node scripts/team/worktree.mjs add frontend feat/journal-filter feat/devteam
node scripts/team/worktree.mjs add qa qa/review-001 feat/devteam
node scripts/team/worktree.mjs add solo bench/solo feat/devteam
node scripts/team/worktree.mjs list
```

## Ограничение песочницы

В `workspace-write` запрещены pipe-процессы. Unit/lint запускаются (скрипты пишут вывод в
файлы), Playwright — нет: `spawn EPERM`. Поэтому e2e для frontend и итоговый `verify --full`
прогоняет оркестратор с `danger-full-access`; это зафиксировано как HITL-эскалация, а не
подмена результата агентом.

## Тулчейн

`team/toolchain.local.json` (gitignored) указывает на
`C:\Users\chechet.d\Desktop\oled-menu-emu\build\tools\...`; `scripts/team/verify.mjs`
подхватывает его в любом worktree, а при отсутствии — ищет `build/tools/` и соседний
`oled-menu-emu/build/tools/`.

## Публикация

- **Репозиторий**: https://github.com/dmitrychechet02-cell/plotnomer-devteam (public)
- **main**: `9cf98c3` (ветка `feat/devteam`)
- **Ветки**: `feat/alarm-hysteresis` @ `4c00f2d`, `feat/journal-filter` @ `9938427`,
  `qa/review-001` @ `5f4cce8`, `bench/solo` @ `8976069`
- **CI**: run #3 — success, https://github.com/dmitrychechet02-cell/plotnomer-devteam/actions/runs/49526452324
- Локальный финальный прогон: 106 unit / 12 e2e, `verify: full ok` (лог `build/team/verify-final.log`).



