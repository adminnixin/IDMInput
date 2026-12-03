@echo off
setlocal
call "%IDM_VS_PATH%\VC\Auxiliary\Build\vcvarsall.bat" %1 >nul
if errorlevel 1 exit /b 1
pushd "%~dp0..\build\%1"
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE "..\..\tests\profile-test.cpp" /link /OUT:profile-test.exe ole32.lib oleaut32.lib uuid.lib user32.lib advapi32.lib
if errorlevel 1 exit /b 1
popd
exit /b 0
