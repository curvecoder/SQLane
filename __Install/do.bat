rem C:\Apps\NSIS3\makensis.exe /DSQLTOOLSVER=20b%1 /DSQLTOOLS_BUILDDIR=Release SQLTools.nsi
C:\Apps\NSIS3\makensis.exe /DSQLTOOLSVER=25b%1 /DSQLTOOLS_BUILDDIR=Release /DNOADMIN=1 SQLTools.nsi

if exist SQLane_25b%1 rmdir /S /Q SQLane_25b%1
mkdir SQLane_25b%1
copy ..\sqlqkref\sqlqkref.chm			SQLane_25b%1
copy ..\_output_\Release\SQLane.chm	SQLane_25b%1
copy ..\_output_\Release\SQLane.exe	SQLane_25b%1
copy ..\SQLTools\License.txt			SQLane_25b%1
copy ..\SQLTools\History.txt			SQLane_25b%1

mkdir SQLane_25b%1\Launcher
copy ..\sqlt-launcher\sqlt-launcher.exe .\SQLane_25b%1\Launcher
copy ..\sqlt-launcher\sqlt-launcher.xml .\SQLane_25b%1\Launcher

pkzip25 -dir -max -add SQLane_25b%1 SQLane_25b%1\*.*
rmdir /S /Q SQLane_25b%1