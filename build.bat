@echo off
echo Kompiliere dplayx.dll (32-Bit) fuer Demonworld: Reborn...
i686-w64-mingw32-gcc.exe -shared -O2 -Wall -Wextra -s -static-libgcc -o dw1_proxy\dplayx.dll dw1_proxy\dplayx.c dw1_proxy\dplayx.def
if %errorlevel% neq 0 (
    echo FEHLER beim Kompilieren! Stelle sicher, dass i686-w64-mingw32-gcc im PATH liegt.
    exit /b 1
)
echo Fertig: dw1_proxy\dplayx.dll erfolgreich erstellt.
