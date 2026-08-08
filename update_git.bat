@echo off
chcp 65001 >nul
title Git Auto Update
cd /d "%~dp0"

echo ============================================
echo   STM32Core Git Auto Update
echo   Auto: add -^> commit -^> push
echo ============================================
echo.

git add .
if errorlevel 1 (
    echo [ERROR] git add failed. Is this a git repository?
    goto done
)

git diff --cached --quiet
if %errorlevel%==0 (
    echo [INFO] No changes to commit. Working tree is clean.
    goto done
)

set MSG=Auto update %date% %time%
git commit -m "%MSG%"
if errorlevel 1 (
    echo [ERROR] Commit failed.
    echo         If first run, set identity first:
    echo         git config --global user.name "Your Name"
    echo         git config --global user.email "you@example.com"
    goto done
)

git push
if errorlevel 1 (
    echo [ERROR] Push failed. Check network / GitHub login / remote.
    goto done
)

echo.
echo [OK] Committed and pushed successfully!

:done
echo.
echo Press any key to exit...
pause >nul
