@echo off
rem Builds the portable SQLane package SQLane_25b%1_x64.zip from the Release.x64 build.
rem SQLane has no installer: the archive is unpacked anywhere and run from there.
rem Usage: do_x64.bat <build number>
if "%1"=="" (
    echo Usage: do_x64.bat ^<build number^>
    exit /b 1
)

if exist SQLane_25b%1_x64 rmdir /S /Q SQLane_25b%1_x64
mkdir SQLane_25b%1_x64
copy ..\sqlqkref\sqlqkref.chm			SQLane_25b%1_x64
copy ..\_output_\Release.x64\SQLane.chm	SQLane_25b%1_x64
copy ..\_output_\Release.x64\SQLane.exe	SQLane_25b%1_x64
copy ..\SQLTools\License.txt			SQLane_25b%1_x64
copy ..\SQLTools\History.txt			SQLane_25b%1_x64

mkdir SQLane_25b%1_x64\Launcher
copy ..\_output_\Release.x64\sqlt-launcher.exe .\SQLane_25b%1_x64\Launcher
copy ..\sqlt-launcher\sqlt-launcher.xml .\SQLane_25b%1_x64\Launcher

powershell -NoProfile -Command "Compress-Archive -Path 'SQLane_25b%1_x64' -DestinationPath 'SQLane_25b%1_x64.zip' -Force"
rmdir /S /Q SQLane_25b%1_x64
