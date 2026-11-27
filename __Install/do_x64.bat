rem C:\Apps\NSIS3\makensis.exe /DSQLTOOLSVER=20b%1 /DSQLTOOLS_BUILDDIR=Release.x64 SQLTools_x64.nsi
C:\Apps\NSIS3\makensis.exe /DSQLTOOLSVER=25b%1 /DSQLTOOLS_BUILDDIR=Release.x64 /DNOADMIN=1 SQLTools_x64.nsi

if exist SQLane_25b%1_x64 rmdir /S /Q SQLane_25b%1_x64
mkdir SQLane_25b%1_x64
copy ..\sqlqkref\sqlqkref.chm			SQLane_25b%1_x64
copy ..\_output_\Release.x64\SQLane.chm	SQLane_25b%1_x64
copy ..\_output_\Release.x64\SQLane.exe	SQLane_25b%1_x64
copy ..\SQLTools\License.txt			SQLane_25b%1_x64
copy ..\SQLTools\History.txt			SQLane_25b%1_x64

mkdir SQLane_25b%1_x64\Launcher
copy ..\sqlt-launcher\sqlt-launcher.exe .\SQLane_25b%1_x64\Launcher
copy ..\sqlt-launcher\sqlt-launcher.xml .\SQLane_25b%1_x64\Launcher

pkzip25 -dir -max -add SQLane_25b%1_x64 SQLane_25b%1_x64\*.*
rmdir /S /Q SQLane_25b%1_x64