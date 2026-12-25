@echo off
echo === Demonworld: Reborn - Build (32-Bit MinGW-w64) ===

echo [1/4] Kompiliere dw1_proxy\dplayx.dll ...
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc -o dw1_proxy\dplayx.dll dw1_proxy\dplayx.c dw1_proxy\dplayx.def -Wl,--enable-stdcall-fixup
if %errorlevel% neq 0 goto :err

echo [2/4] Kompiliere kampagne_proxy\smackw32.dll ...
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc -o kampagne_proxy\smackw32.dll kampagne_proxy\smackw32.c kampagne_proxy\smackw32.def -Wl,--enable-stdcall-fixup
if %errorlevel% neq 0 goto :err

echo [3/4] Kompiliere lsdll_proxy\lsdll.dll ...
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc -o lsdll_proxy\lsdll.dll lsdll_proxy\lsdll.c lsdll_proxy\lsdll.def -Wl,--enable-stdcall-fixup
if %errorlevel% neq 0 goto :err

echo [4/4] Kompiliere launcher\Demonworld_Start.exe ...
i686-w64-mingw32-gcc -O2 -Wall -Wextra -Werror -s -mwindows -static-libgcc -o launcher\Demonworld_Start.exe launcher\Demonworld_Start.c -lwinmm
if %errorlevel% neq 0 goto :err

echo.
echo Alle 4 Dateien erfolgreich erstellt!
exit /b 0

:err
echo FEHLER beim Kompilieren! Stelle sicher, dass i686-w64-mingw32-gcc im PATH liegt.
exit /b 1
