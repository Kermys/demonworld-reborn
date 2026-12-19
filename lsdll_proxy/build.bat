@echo off
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc -o lsdll.dll lsdll.c lsdll.def
if errorlevel 1 (
    echo Build FAILED!
    exit /b 1
)
echo Build OK: lsdll.dll
