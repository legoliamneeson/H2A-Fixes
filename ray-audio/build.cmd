@echo off
setlocal
cd /d "%~dp0"
where clang-cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
where clang-cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "EXT=%USERPROFILE%\Documents\renodx\external"
set "MH=%EXT%\minhook"
set "SA=%~dp0deps\steamaudio"

if not exist hook.obj clang-cl /nologo /O2 /MT /c "%MH%\src\buffer.c" "%MH%\src\hook.c" "%MH%\src\trampoline.c" "%MH%\src\hde\hde64.c" || exit /b 1

clang-cl /nologo /std:c++17 /EHsc /O2 /MT /LD /D_CRT_SECURE_NO_WARNINGS ^
  /I"%MH%\include" /I"%SA%\include" ^
  mcc_ray_audio.cpp buffer.obj hook.obj trampoline.obj hde64.obj ^
  /link "%SA%\lib\windows-x64\phonon.lib" user32.lib ole32.lib /OUT:MCCRayAudio.dll || exit /b 1

copy /Y "%SA%\lib\windows-x64\phonon.dll" "%~dp0phonon.dll" >nul

clang-cl /nologo /std:c++17 /EHsc /O2 /MT /D_CRT_SECURE_NO_WARNINGS test_ray_audio.cpp /link user32.lib /OUT:test_ray_audio.exe || exit /b 1

clang-cl /nologo /std:c++17 /EHsc /O2 /MT /D_CRT_SECURE_NO_WARNINGS mcc_audio_tuner.cpp /link user32.lib gdi32.lib comctl32.lib dwmapi.lib /SUBSYSTEM:WINDOWS /OUT:MCCAudioTuner.exe || exit /b 1

echo Built MCCRayAudio.dll + test_ray_audio.exe + MCCAudioTuner.exe
