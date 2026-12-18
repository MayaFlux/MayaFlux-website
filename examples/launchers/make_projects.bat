@echo off
rem Temporary: lets a double-click run make_projects.py until Weave can create projects from a folder.
cd /d "%~dp0"
where py >nul 2>nul && (py make_projects.py %*) || (python make_projects.py %*)
echo.
pause
