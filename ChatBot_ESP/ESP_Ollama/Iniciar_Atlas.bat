@echo off
chcp 65001 >nul 2>&1
title Atlas - asistente de voz
cd /d "%~dp0pc_server"

echo.
echo  ============================================================
echo    ATLAS  -  asistente de voz local
echo  ============================================================
echo.
echo  Este programa enciende el servidor que habla con tu ESP32.
echo  Deja esta ventana abierta mientras uses el asistente.
echo.

REM ---------------------------------------------------------------- 1. Python
set "PY=C:\Users\EdwinQuintero\anaconda3\envs\ollama_voice\python.exe"
if not exist "%PY%" (
  echo  [ERROR] No encuentro el entorno "ollama_voice".
  echo.
  echo    Buscado en:
  echo      %PY%
  echo.
  echo    Si moviste Anaconda, abre este archivo con el Bloc de notas
  echo    y corrige la linea que empieza por  set "PY="
  echo.
  pause
  exit /b 1
)

REM ---------------------------------------------- 2. Ajustes de latencia
REM Mantiene el modelo en memoria 30 min (Ollama usa 5 por defecto). Sin esto,
REM cada pausa larga recarga el modelo y la siguiente pregunta tarda ~3 s mas.
set "OLLAMA_KEEP_ALIVE=30m"

REM Silencio que Atlas espera antes de dar por terminado tu turno.
REM Como ahora hay que decir "Atlas" para activarlo, se puede bajar a 0,8 s sin
REM que el ruido de fondo abra turnos. Si te corta, subelo a 1,1.
if not defined VA_VAD_SILENCE set "VA_VAD_SILENCE=0.8"

REM ------------------------------------- 2b. Palabra de activacion (Vosk)
"%PY%" -c "import vosk" >nul 2>&1
if errorlevel 1 (
  echo  [AVISO] Falta el paquete vosk: Atlas escuchara SIEMPRE, sin palabra.
  echo          Instalalo con:  "%PY%" -m pip install vosk
  echo.
)
if not exist "models\vosk-model-small-es-0.42" (
  echo  [AVISO] Falta la carpeta pc_server\models\vosk-model-small-es-0.42
  echo          Sin ella no hay palabra de activacion.
  echo.
)

REM ------------------------------------------------------------- 3. Puerto libre
powershell -NoProfile -Command "try{$l=New-Object Net.Sockets.TcpListener([Net.IPAddress]::Any,8765);$l.Start();$l.Stop();exit 0}catch{exit 1}" >nul 2>&1
if errorlevel 1 (
  echo  [AVISO] El puerto 8765 ya esta ocupado.
  echo.
  echo    Probablemente Atlas ya esta abierto en otra ventana.
  echo    Cierra esa ventana y vuelve a intentarlo.
  echo.
  pause
  exit /b 1
)

REM ----------------------------------------------------------------- 4. Ollama
powershell -NoProfile -Command "try{Invoke-WebRequest -UseBasicParsing 'http://127.0.0.1:11434/api/tags' -TimeoutSec 3 | Out-Null; exit 0}catch{exit 1}" >nul 2>&1
if not errorlevel 1 goto ollama_ok

echo  [..] Ollama no esta en marcha. Iniciandolo...
where ollama >nul 2>&1
if errorlevel 1 (
  echo.
  echo  [ERROR] Ollama no esta instalado o no esta en el PATH.
  echo          Descargalo en: https://ollama.com/download
  echo.
  pause
  exit /b 1
)
start "Ollama" /min ollama serve
set /a _espera=0
:esperar_ollama
ping -n 3 127.0.0.1 >nul 2>&1
powershell -NoProfile -Command "try{Invoke-WebRequest -UseBasicParsing 'http://127.0.0.1:11434/api/tags' -TimeoutSec 3 | Out-Null; exit 0}catch{exit 1}" >nul 2>&1
if not errorlevel 1 goto ollama_ok
set /a _espera+=1
if %_espera% lss 15 goto esperar_ollama
echo.
echo  [ERROR] Ollama no respondio en 30 segundos.
echo          Abre Ollama manualmente y vuelve a ejecutar este archivo.
echo.
pause
exit /b 1

:ollama_ok
echo  [OK] Ollama esta en marcha.

REM --------------------------------------------------------------- 5. IP del PC
for /f "delims=" %%i in ('powershell -NoProfile -Command "(Get-NetIPAddress -AddressFamily IPv4 -InterfaceAlias 'Wi-Fi' -ErrorAction SilentlyContinue).IPAddress"') do set "ATLAS_IP=%%i"
if not defined ATLAS_IP goto sin_ip
echo  [OK] IP de este equipo (Wi-Fi): %ATLAS_IP%
echo       Debe coincidir con PC_HOST en secrets.h del ESP32.
goto arrancar

:sin_ip
echo  [..] No pude leer la IP de la interfaz Wi-Fi.
echo       Comprueba con ipconfig cual es la IPv4 correcta.

:arrancar
echo.
echo  ------------------------------------------------------------
echo   Servidor en marcha. Para detenerlo: Ctrl+C o cerrar.
echo  ------------------------------------------------------------
echo.
echo   Cuando la placa este encendida y conectada veras:
echo     [+] ESP32 conectado
echo   Si no aparece, revisa que el ESP32 este encendido y en la
echo   misma red WiFi. Al conectar, el altavoz dira el saludo.
echo.

REM --verbose muestra el diagnostico. Quitalo cuando todo vaya bien.
"%PY%" -u satellite.py --greet --verbose %*

echo.
echo  El servidor se ha detenido.
echo.
pause
exit /b 0