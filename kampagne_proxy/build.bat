@echo off
i686-w64-mingw32-gcc -shared -O2 -Wall -Wextra -Werror -s -static-libgcc -o smackw32.dll smackw32.c smackw32.def
if errorlevel 1 (
    echo Build FAILED!
    exit /b 1
)
echo Build OK: smackw32.dll
