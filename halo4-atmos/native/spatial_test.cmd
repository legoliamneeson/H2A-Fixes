@echo off
setlocal
cd /d "%~dp0"
set "SDK=C:\Program Files (x86)\Audiokinetic\Wwise v2013.2.9 build 4872\SDK"
set "PATH=%SDK%\x64_vc110\Release\bin;%PATH%"
clang-cl /nologo /std:c++17 /EHsc /O2 /MT /DAK_OPTIMIZED /DH4_SPATIAL /DPROBE_TEST /Fe:spatial_test.exe ole32.lib winmm.lib /I"%SDK%\include" binding_test.cpp "%SDK%\x64_vc110\Release\lib\AkSoundEngineDLL.lib" || exit /b 1
set "test=%CD%\spatial_test.exe"
cd /d "%SDK%\samples\IntegrationDemo\WwiseProject\GeneratedSoundBanks\Windows"
"%test%" %*
