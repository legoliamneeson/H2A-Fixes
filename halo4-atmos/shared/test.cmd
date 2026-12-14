@echo off
clang-cl /nologo /O2 /EHsc /std:c++17 check.cpp ole32.lib || exit /b 1
check.exe %*
