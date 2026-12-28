@echo off
path C:\BIN
set include=C:\DDK\286\INC;C:\INCLUDE
set lib=C:\LIB
CL /nologo /c /G0 /Gw /AS /W3 /Od WINVIEW.C > BUILD.LOG
if errorlevel 1 goto end
LINK4 /NOE /NOD @WINVIEW.RSP >> BUILD.LOG
:end
exit
