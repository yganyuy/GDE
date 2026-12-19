@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

rem ============================================================
rem   BiSafeLink upload to GDE
rem   Script name must NOT be git.bat: a git.bat in the current
rem   directory would shadow the real git.exe command.
rem ============================================================
if not defined REPO set "REPO=https://github.com/yganyuy/GDE.git"
if not defined DEFAULT_BRANCH set "DEFAULT_BRANCH=main"
if not defined TARGET_SUBDIR set "TARGET_SUBDIR=BiSafeLink"
set "CLONE_DIR=%TEMP%\bsl_gde_push"

echo ============================================
echo   Upload BiSafeLink to GitHub
echo   Repo: %REPO%
echo   Default branch: %DEFAULT_BRANCH%
echo   Repo folder: %TARGET_SUBDIR%
echo ============================================
echo.

where git.exe >nul 2>nul || (echo [ERROR] git.exe was not found in PATH. & pause & exit /b 1)

set "BRANCH="
set /p "BRANCH=Enter branch name (blank = %DEFAULT_BRANCH%): "
if not defined BRANCH set "BRANCH=%DEFAULT_BRANCH%"
echo.
echo Branch: !BRANCH!
echo.

echo Temp dir: %CLONE_DIR%
echo [1/4] Preparing temporary repository...
if exist "%CLONE_DIR%\.git" (
    git.exe -C "%CLONE_DIR%" reset --hard HEAD >nul 2>nul
    git.exe -C "%CLONE_DIR%" clean -fd >nul 2>nul
) else (
    if exist "%CLONE_DIR%" rmdir /s /q "%CLONE_DIR%"
    git.exe clone "%REPO%" "%CLONE_DIR%" || (echo [ERROR] git clone failed. & pause & exit /b 1)
)

git.exe -C "%CLONE_DIR%" remote remove origin >nul 2>nul
git.exe -C "%CLONE_DIR%" remote add origin "%REPO%" || (echo [ERROR] git remote setup failed. & pause & exit /b 1)
git.exe -C "%CLONE_DIR%" fetch origin --prune || (echo [ERROR] git fetch failed. & pause & exit /b 1)

git.exe -C "%CLONE_DIR%" rev-parse --verify "refs/remotes/origin/!BRANCH!" >nul 2>nul
if errorlevel 1 (
    git.exe -C "%CLONE_DIR%" checkout -B "!BRANCH!" || (echo [ERROR] git checkout failed. & pause & exit /b 1)
) else (
    git.exe -C "%CLONE_DIR%" checkout -B "!BRANCH!" "origin/!BRANCH!" || (echo [ERROR] git checkout failed. & pause & exit /b 1)
    git.exe -C "%CLONE_DIR%" reset --hard "origin/!BRANCH!" || (echo [ERROR] git reset failed. & pause & exit /b 1)
)

echo.
echo [2/4] Copying BiSafeLink source...
robocopy "%CD%" "%CLONE_DIR%\%TARGET_SUBDIR%" /MIR /XD build .git .godot bin /XF .sconsign.dblite *.dblite *.obj *.os *.exp *.lib *.dll *.so *.dylib *.pdb *.ilk
if errorlevel 8 (echo [ERROR] robocopy failed. & pause & exit /b 1)

cd /d "%CLONE_DIR%"
git.exe config user.name "yganyuy"
git.exe config user.email "yganyuy@users.noreply.github.com"

echo.
echo [3/4] Committing changes...
git.exe add -A || (echo [ERROR] git add failed. & pause & exit /b 1)

git.exe diff --cached --quiet
if errorlevel 1 (
    set "DT=!DATE:/=-! !TIME:~0,8!"
    git.exe commit -m "Update BiSafeLink BSL GDExtension !DT!" || (echo [ERROR] git commit failed. & pause & exit /b 1)
    echo Commit created.
) else (
    echo No changes to commit.
)

echo.
echo [4/4] Pushing to remote...
git.exe push -u origin "!BRANCH!" || (echo [ERROR] git push failed. See the Git output above. & pause & exit /b 1)

echo.
echo ============================================
echo   Upload complete
echo   Repo: %REPO%
echo   Branch: !BRANCH!
echo   Folder: !TARGET_SUBDIR!
echo ============================================
pause
endlocal
exit /b 0
