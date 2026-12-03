@echo off
setlocal
if "%IDM_VS_PATH%"=="" exit /b 1
call "%IDM_VS_PATH%\VC\Auxiliary\Build\vcvarsall.bat" %1 >nul
if errorlevel 1 exit /b 1
pushd "%~dp0..\..\build\rime-m0\sdk-%1"
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /W4 /Idist\include "..\..\..\tools\rime\probe.cpp" /link /OUT:rime-probe.exe /DYNAMICBASE /NXCOMPAT /MANIFEST:EMBED /MANIFESTINPUT:"..\..\..\tools\rime\probe.manifest"
if errorlevel 1 exit /b 1
popd
