@echo off
if exist "%~dp0node.exe" (
    "%~dp0node.exe" "%~dp0trace.cjs" %*
) else (
    node "%~dp0trace.cjs" %*
)
exit /b %ERRORLEVEL%
