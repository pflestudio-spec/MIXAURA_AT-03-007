@echo off
REM MIXAURA AT 2001 - instalador VST3 (execute como Administrador)
setlocal
set "SRC=%~dp0VST3\MIXAURA AT 2001.vst3"
set "DST=%CommonProgramFiles%\VST3"

net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Clique com o botao direito em INSTALAR.bat e escolha "Executar como administrador".
  pause
  exit /b 1
)

if not exist "%SRC%" (
  echo Plugin nao encontrado em: "%SRC%"
  pause
  exit /b 1
)

if not exist "%DST%" mkdir "%DST%"
if exist "%DST%\MIXAURA AT 2001.vst3" rmdir /s /q "%DST%\MIXAURA AT 2001.vst3"
xcopy "%SRC%" "%DST%\MIXAURA AT 2001.vst3\" /E /I /Y >nul

echo.
echo Instalado em: %DST%\MIXAURA AT 2001.vst3
echo No FL Studio: Options ^> Manage plugins ^> Find plugins.
pause
