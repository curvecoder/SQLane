@echo off
rem Builds the portable SQLane package SQLane_25b%1.zip from the Release build.
rem SQLane has no installer: the archive is unpacked anywhere and run from there.
rem Usage: do.bat <build number>
if "%1"=="" (
    echo Usage: do.bat ^<build number^>
    exit /b 1
)

if exist SQLane_25b%1 rmdir /S /Q SQLane_25b%1
mkdir SQLane_25b%1
copy ..\sqlqkref\sqlqkref.chm			SQLane_25b%1
copy ..\_output_\Release\SQLane.chm	SQLane_25b%1
copy ..\_output_\Release\SQLane.exe	SQLane_25b%1
copy ..\SQLTools\License.txt			SQLane_25b%1
copy ..\SQLTools\History.txt			SQLane_25b%1

mkdir SQLane_25b%1\Launcher
copy ..\_output_\Release\sqlt-launcher.exe .\SQLane_25b%1\Launcher
copy ..\sqlt-launcher\sqlt-launcher.xml .\SQLane_25b%1\Launcher

powershell -NoProfile -Command "Compress-Archive -Path 'SQLane_25b%1' -DestinationPath 'SQLane_25b%1.zip' -Force"
rmdir /S /Q SQLane_25b%1
