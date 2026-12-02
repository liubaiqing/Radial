@echo off
"%~dp0node.exe" "%~dp0cli.cjs" %*
exit /b %ERRORLEVEL%
