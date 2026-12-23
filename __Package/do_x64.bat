@echo off
setlocal
rem Builds the portable SQLane package SQLane_<version>_x64.zip from the Release.x64 build.
rem SQLane has no installer: the archive is unpacked anywhere and run from there.
rem The version is the ProductVersion of the built SQLane.exe (SQLTools\VersionInfo.rh), so the
rem archive cannot carry another number than the program it holds.
rem Usage: do_x64.bat
set EXE=..\_output_\Release.x64\SQLane.exe
if not exist %EXE% (
    echo %EXE% not found: build the Release.x64 configuration first.
    exit /b 1
)
set VERSION=
for /f "usebackq delims=" %%v in (`powershell -NoProfile -Command "(Get-Item '%EXE%').VersionInfo.ProductVersion"`) do set VERSION=%%v
if "%VERSION%"=="" (
    echo Cannot read the version of %EXE%.
    exit /b 1
)
set PACKAGE=SQLane_%VERSION%_x64

if exist %PACKAGE% rmdir /S /Q %PACKAGE%
mkdir %PACKAGE%
copy ..\sqlqkref\sqlqkref.chm			%PACKAGE%
copy ..\_output_\Release.x64\SQLane.chm	%PACKAGE%
copy %EXE%					%PACKAGE%
copy ..\_output_\Release.x64\SQLaneHub.exe	%PACKAGE%
copy ..\SQLTools\License.txt			%PACKAGE%
copy ..\SQLTools\History.txt			%PACKAGE%
copy ..\README.md				%PACKAGE%
copy ..\NOTICE.md				%PACKAGE%
copy ..\SQLTools\ThirdParty\WebView2\x64\WebView2Loader.dll	%PACKAGE%

rem A release must not tell where, or by whom, it was built: stop before the archive when a file holds
rem a folder of the build machine or a private term (tools\Test-PackageTraces.ps1).
powershell -NoProfile -ExecutionPolicy Bypass -File ..\tools\Test-PackageTraces.ps1 -Path %PACKAGE%
if errorlevel 1 (
    echo %PACKAGE% holds a trace of the build machine: no archive written.
    rmdir /S /Q %PACKAGE%
    exit /b 1
)

powershell -NoProfile -Command "Compress-Archive -Path '%PACKAGE%' -DestinationPath '%PACKAGE%.zip' -Force"
rmdir /S /Q %PACKAGE%
