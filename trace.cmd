@echo off
"%~dp0node.exe" "%~dp0trace.cjs" %*
exit /b %ERRORLEVEL%
