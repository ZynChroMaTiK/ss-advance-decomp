@echo off
setlocal
python "%~dp0scripts\play-mod.py" %*
exit /b %ERRORLEVEL%
