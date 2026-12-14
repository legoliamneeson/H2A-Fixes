@echo off
setlocal
cd /d "%~dp0"
where clang-cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
where clang-cl >nul 2>nul || call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "SDK=C:\Program Files (x86)\Audiokinetic\Wwise v2013.2.9 build 4872\SDK"
clang --target=x86_64-pc-windows-msvc -c winhttp_fwd.S -o winhttp_fwd.obj || exit /b 1
clang-cl /nologo /std:c++17 /EHsc /O2 /MT /LD /DAK_OPTIMIZED /DH4_SPATIAL /DH4_STANDALONE /I"%SDK%\include" addon.cpp winhttp_fwd.obj /link /DEF:winhttp.def user32.lib ole32.lib /OUT:winhttp.dll || exit /b 1
