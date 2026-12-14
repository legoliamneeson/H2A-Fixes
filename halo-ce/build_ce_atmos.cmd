@echo off
setlocal
cd /d "%~dp0"
where clang-cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
where clang-cl >nul 2>nul || call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "EXT=%USERPROFILE%\Documents\renodx\external"
set "MH=%EXT%\minhook"
if not exist hook.obj clang-cl /nologo /O2 /MT /c "%MH%\src\buffer.c" "%MH%\src\hook.c" "%MH%\src\trampoline.c" "%MH%\src\hde\hde64.c" || exit /b 1
clang-cl /nologo /std:c++17 /EHsc /O2 /MT /LD /I"%MH%\include" ce_atmos.cpp buffer.obj hook.obj trampoline.obj hde64.obj /link user32.lib ole32.lib /OUT:HaloCEAtmos.dll || exit /b 1
