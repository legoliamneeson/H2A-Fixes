@echo off
rem Builds 64-bit mss64.dll (spatial-v3 with 7.1.4 Dolby Atmos) using Clang + VS 2022 BuildTools (x64).
clang -m64 -O2 -Wall -D_CRT_SECURE_NO_WARNINGS -fuse-ld=lld -shared -o ..\mss64.dll mss64_proxy.c spatial_atmos.c mss64_fwd.S mss64.res -Wl,/DEF:mss64_nofwd.def -luser32 -lole32 -luuid || exit /b 1
echo Built ..\mss64.dll
