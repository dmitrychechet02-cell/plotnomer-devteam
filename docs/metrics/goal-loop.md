# Фоновая петля /goal: результат прогона

- **Дата**: 2026-12-15, 14:01 MSK
- **Команда**: `node scripts/team/goal-loop.mjs --goal nightly --max-rounds 1 --budget-min 25`
- **Конфиг**: `team/goals/nightly.json` (полный verify + проверка handoff)
- **Результат**: зелёный за 1 раунд, exit 0, 0.2 мин из 25
- **Логи**: `build/goal-loop/nightly-2026-12-15T11-01-27-497Z.jsonl` и `*-summary.json`

## Вывод петли

```
verify: full ok
[nightly] шаг handoff-check: node scripts/team/check-handoff.mjs
| HO-001-backend | ✅ | ✅ | ✅ | approve |
| HO-002-frontend | ✅ | ✅ | ✅ | approve |
handoff: ok
[nightly] раунд 1/1: зелёный
[nightly] ok за 1 раунд(а)
```

## Что проверяла петля

1. `node scripts/team/verify.mjs --full` — C-линт (ARM freestanding + wasm + формат),
   JS-линт (ESLint + Prettier), 106 unit с ASan/UBSan, 12 e2e Playwright.
2. `node scripts/team/check-handoff.mjs` — брифы, отчёты, QA-вердикты `approve`.

## Cron

`.github/workflows/nightly.yml` запускает ту же петлю по расписанию `17 3 * * *` (UTC) и по
`workflow_dispatch`, выгружает артефакты и открывает/обновляет issue при падении. Локальный
прогон выше — доказательство, что конфиг и скрипт рабочие; в CI один раунд по умолчанию.
