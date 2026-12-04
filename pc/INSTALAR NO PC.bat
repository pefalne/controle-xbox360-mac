@echo off
chcp 65001 >nul
title Controle do Mac - instalacao
net session >nul 2>&1 || (powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs" & exit /b)
cd /d "%~dp0"
set "PS=powershell -NoProfile -Command [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12;"

echo [1/6] Python...
call :achar_python
if defined PYEXE (echo usando "%PYEXE%" & goto pip)
echo Baixando o Python do site oficial (python.org)...
%PS% "Invoke-WebRequest -UseBasicParsing 'https://www.python.org/ftp/python/3.12.10/python-3.12.10-amd64.exe' -OutFile \"$env:TEMP\python-instalador.exe\""
if not exist "%TEMP%\python-instalador.exe" (echo ERRO ao baixar o Python. Confira a internet do PC. & pause & exit /b)
echo Instalando o Python (pode levar uns minutos)...
"%TEMP%\python-instalador.exe" /quiet InstallAllUsers=1 PrependPath=1 Include_launcher=1 Include_pip=1 Include_test=0
del "%TEMP%\python-instalador.exe" >nul 2>&1
call :achar_python
if not defined PYEXE (echo ERRO: o Python nao instalou. Mande print desta janela. & pause & exit /b)

:pip
"%PYEXE%" -m pip --version >nul 2>&1 && goto vgamepad
echo Instalando o pip...
"%PYEXE%" -m ensurepip --upgrade >nul 2>&1
"%PYEXE%" -m pip --version >nul 2>&1 && goto vgamepad
%PS% "Invoke-WebRequest -UseBasicParsing 'https://bootstrap.pypa.io/get-pip.py' -OutFile \"$env:TEMP\get-pip.py\""
"%PYEXE%" "%TEMP%\get-pip.py"
"%PYEXE%" -m pip --version >nul 2>&1 || (echo ERRO: pip nao instalou. Mande print desta janela. & pause & exit /b)

:vgamepad
echo [2/6] Biblioteca do controle virtual (vgamepad)...
"%PYEXE%" -m pip install --upgrade vgamepad || (echo ERRO no pip. Mande print desta janela. & pause & exit /b)

echo [3/6] Driver ViGEmBus (controle virtual)...
sc query ViGEmBus >nul 2>&1
if not errorlevel 1 (echo ja instalado. & goto sunshine)
for /f "delims=" %%d in ('""%PYEXE%" -c "import importlib.util,os;print(os.path.dirname(importlib.util.find_spec('vgamepad').origin))""') do set "VG=%%d"
for /r "%VG%" %%m in (ViGEmBus*x64*.msi) do msiexec /i "%%m" /passive /norestart
sc query ViGEmBus >nul 2>&1 || echo AVISO: o ViGEmBus nao instalou. Mande print desta janela.

:sunshine
echo [4/6] Sunshine (imagem e som para o Moonlight)...
sc query SunshineService >nul 2>&1
if not errorlevel 1 (echo ja instalado. & goto firewall)
echo Baixando o Sunshine (versao AMD64, a certa para o i7)...
%PS% "Invoke-WebRequest -UseBasicParsing 'https://github.com/LizardByte/Sunshine/releases/download/v2026.914.233613/Sunshine-Windows-AMD64-installer.msi' -OutFile \"$env:TEMP\sunshine.msi\""
if not exist "%TEMP%\sunshine.msi" (echo ERRO ao baixar o Sunshine. & goto firewall)
msiexec /i "%TEMP%\sunshine.msi" /passive /norestart
del "%TEMP%\sunshine.msi" >nul 2>&1

:firewall
echo [5/6] Firewall (so aceita o Tailscale)...
netsh advfirewall firewall delete rule name="Controle do Mac" >nul 2>&1
netsh advfirewall firewall add rule name="Controle do Mac" dir=in action=allow protocol=UDP localport=45360 remoteip=100.64.0.0/10 >nul

echo [6/6] Ligar sozinho com o Windows...
if not exist "%ProgramData%\ControleMac" mkdir "%ProgramData%\ControleMac"
copy /y "receptor.pyw" "%ProgramData%\ControleMac\receptor.pyw" >nul
for %%i in ("%PYEXE%") do set "PYW=%%~dpipythonw.exe"
schtasks /end /tn "ControleMac" >nul 2>&1
powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='pythonw.exe' OR Name='python.exe'\" | Where-Object { $_.CommandLine -like '*receptor.pyw*' } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }"
del "%ProgramData%\ControleMac\receptor.log" >nul 2>&1
timeout /t 2 /nobreak >nul
schtasks /delete /tn "ControleMac" /f >nul 2>&1
schtasks /create /tn "ControleMac" /sc onlogon /rl highest /tr "\"%PYW%\" \"%ProgramData%\ControleMac\receptor.pyw\"" /f >nul
schtasks /run /tn "ControleMac" >nul

echo.
echo PRONTO. O receptor ja esta ligado e vai ligar sozinho sempre que o Windows iniciar.
echo Agora abra no navegador do PC:  https://localhost:47990  e crie usuario e senha do Sunshine.
echo Log do controle: %ProgramData%\ControleMac\receptor.log
pause
exit /b

:achar_python
set "PYEXE="
for %%p in ("%ProgramFiles%\Python312\python.exe" "%LocalAppData%\Programs\Python\Python312\python.exe") do (
  if not defined PYEXE if exist "%%~p" (
    "%%~p" -c "import sys" >nul 2>&1 && set "PYEXE=%%~p"
  )
)
exit /b
