@echo off
rem Native Tests unter Windows – benötigt g++ im PATH (MSYS2/MinGW, z. B. "winget install MSYS2.MSYS2")
rem oder Git-Bash: dann einfach  bash run_tests.sh
where bash >nul 2>nul && ( bash "%~dp0run_tests.sh" & exit /b %errorlevel% )
echo bash nicht gefunden – bitte Git for Windows oder MSYS2 installieren.
exit /b 1
