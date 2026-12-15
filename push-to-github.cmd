@echo off
chcp 65001 >nul
cd /d "%~dp0"

echo === 1/2: push main ===
git push origin main
if errorlevel 1 goto fail

echo === 2/2: push feature branch ===
git push origin feat/units-g-cm3
if errorlevel 1 goto fail

echo.
echo Готово. Откройте PR:
echo https://github.com/dmitrychechet02-cell/plotnomer-menu-emu/compare/main...feat/units-g-cm3?expand=1
start "" "https://github.com/dmitrychechet02-cell/plotnomer-menu-emu/compare/main...feat/units-g-cm3?expand=1"
pause
exit /b 0

:fail
echo.
echo ОШИБКА PUSH. Скопируйте текст выше и пришлите его в чат.
pause
exit /b 1
