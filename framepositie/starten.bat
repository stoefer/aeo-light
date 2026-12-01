@echo off
setlocal
cd /d "%~dp0"

set "PY="
where py >nul 2>&1 && set "PY=py -3"
if not defined PY (
  where python >nul 2>&1 && set "PY=python"
)

if not defined PY goto :missing

%PY% -c "import sys; raise SystemExit(0 if sys.version_info >= (3, 10) else 1)" >nul 2>&1
if errorlevel 1 goto :missing

echo Framepositie: bibliotheek Pillow controleren...
%PY% -m pip install -r "%~dp0requirements.txt"
if errorlevel 1 (
  echo.
  echo Pillow kon niet geinstalleerd worden. Controleer de internetverbinding en probeer opnieuw.
  pause
  exit /b 1
)

echo.
echo De preview opent op http://127.0.0.1:8765
echo Sluiten: dit venster sluiten of Ctrl+C.
echo.
start "" cmd /c "timeout /t 2 /nobreak >nul & start http://127.0.0.1:8765"
%PY% "%~dp0framepositie.py"
exit /b %errorlevel%

:missing
echo.
echo Python 3.10 of nieuwer is niet gevonden.
echo Het commando python3 op Windows is vaak alleen een alias van de Microsoft Store
echo en start dit programma niet.
echo.
echo Installeer Python vanaf https://www.python.org/downloads/
echo Zet bij de installatie deze twee opties aan:
echo   - Use admin privileges when installing py.exe
echo   - Add python.exe to PATH
echo.
echo Daarna dit venster sluiten, een nieuw PowerShell-venster openen, en starten.bat opnieuw draaien.
echo Werkt python3 nog steeds niet, schakel dan de Store-alias uit via
echo Instellingen, Apps, Geavanceerde app-instellingen, Aliassen voor het uitvoeren van apps.
echo.
pause
exit /b 1
