@echo off
setlocal
if "%IDM_VS_PATH%"=="" exit /b 1
call "%IDM_VS_PATH%\VC\Auxiliary\Build\vcvarsall.bat" %1 >nul
if errorlevel 1 exit /b 1
pushd "%~dp0..\native\tip"
rc /nologo /c 65001 /fo "..\..\build\%1\tip.res" tip.rc
if errorlevel 1 exit /b 1
popd
pushd "%~dp0..\native\control"
rc /nologo /c 65001 /fo "..\..\build\%1\control.res" control.rc
if errorlevel 1 exit /b 1
popd
pushd "%~dp0..\build\%1"
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE /DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00 /LD "..\..\native\engine\engine.cpp" "..\..\native\inputscope-guids.cpp" "..\..\native\tip\tip.cpp" "..\..\native\tip\ui.cpp" "..\..\native\tip\server.cpp" tip.res /link /DEF:"..\..\native\tip\tip.def" /OUT:IDMInput.dll /DYNAMICBASE /NXCOMPAT /GUARD:CF ole32.lib oleaut32.lib uuid.lib user32.lib gdi32.lib advapi32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE "..\..\native\control\control.cpp" control.res /link /OUT:IDMControl.exe /SUBSYSTEM:WINDOWS /MANIFEST:NO /DYNAMICBASE /NXCOMPAT ole32.lib oleaut32.lib uuid.lib user32.lib gdi32.lib advapi32.lib shell32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE "..\..\native\engine\engine.cpp" "..\..\tests\engine-tests.cpp" tip.res /link /OUT:engine-tests.exe ole32.lib oleaut32.lib uuid.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE "..\..\native\inputscope-guids.cpp" "..\..\tests\tsf-tests.cpp" /link /OUT:tsf-tests.exe ole32.lib oleaut32.lib uuid.lib user32.lib gdi32.lib advapi32.lib shell32.lib
if errorlevel 1 exit /b 1
popd
exit /b 0
