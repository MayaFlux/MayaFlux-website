@echo off
rem Lets a double-click run make_projects.py.
cd /d "%~dp0"
where py >nul 2>nul && (py make_projects.py %*) || (python make_projects.py %*)
echo.
pause
