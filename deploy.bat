@echo off
setlocal
cd /d "%~dp0"

if not defined BMDS_HOST set "BMDS_HOST=bmds-p4.local"
if not defined BMDS_USER set "BMDS_USER=root"
if not defined BMDS_DEST set "BMDS_DEST=/sd0/p0/bin"
set "PROGRAM=manic_miner"

echo ========================================
echo Compilazione %PROGRAM%
echo ========================================
cmake --build build --target %PROGRAM%
if errorlevel 1 goto build_error

if not exist "build\%PROGRAM%.elf" goto missing_elf

echo.
echo ========================================
echo Trasferimento LAN verso %BMDS_HOST%
echo ========================================
scp "build\%PROGRAM%.elf" "%BMDS_USER%@%BMDS_HOST%:%BMDS_DEST%/%PROGRAM%.elf"
if errorlevel 1 goto transfer_error

echo.
echo ========================================
echo DEPLOY COMPLETATO
echo %BMDS_DEST%/%PROGRAM%.elf
echo ========================================
pause
exit /b 0

:build_error
echo ERRORE: compilazione fallita.
goto failed

:missing_elf
echo ERRORE: file ELF non trovato.
goto failed

:transfer_error
echo ERRORE: trasferimento SCP fallito.
goto failed

:failed
pause
exit /b 1
