@echo off
setlocal
cd /d "%~dp0"
set "SDK=C:\Program Files (x86)\Audiokinetic\Wwise v2013.2.9 build 4872\SDK"
if not defined RESHADE_INCLUDE set "RESHADE_INCLUDE=%USERPROFILE%\Documents\renodx\external\reshade\include"
clang-cl /nologo /std:c++17 /EHsc /O2 /MT /LD /DAK_OPTIMIZED /DH4_SPATIAL /I"%SDK%\include" /I"%RESHADE_INCLUDE%" addon.cpp /link user32.lib ole32.lib /OUT:H4AudioProbe.addon64 || exit /b 1
