@echo off
cd /d "%~dp0"
chcp 65001 >nul

echo ====================================================
echo [1/4] 正在编译 Windows Debug...
echo ====================================================
python -m SCons platform=windows target=template_debug
if %ERRORLEVEL% NEQ 0 goto error

echo.
echo ====================================================
echo [2/4] 正在编译 Windows Release...
echo ====================================================
python -m SCons platform=windows target=template_release
if %ERRORLEVEL% NEQ 0 goto error

echo.
echo ====================================================
echo [3/4] 正在编译 Android Debug (arm64)...
echo ====================================================
python -m SCons platform=android arch=arm64 target=template_debug
if %ERRORLEVEL% NEQ 0 goto error

echo.
echo ====================================================
echo [4/4] 正在编译 Android Release (arm64)...
echo ====================================================
python -m SCons platform=android arch=arm64 target=template_release
if %ERRORLEVEL% NEQ 0 goto error

echo.
echo ====================================================
echo 全部编译任务完成！
echo 输出目录：addons\bsl\bin\平台目录\
echo ====================================================
pause
exit

:error
echo.
echo [错误] 编译失败，请检查上面的报错信息！
pause
exit
