@echo off
PATH C:\BIN;Z:\
SET INCLUDE=C:\DDK\286\INC;C:\INCLUDE
SET LIB=C:\LIB;C:\DDK\286\LIB
CL /nologo /G0 /Gw /AS /W3 /Od /c WINVIEW.C >BUILD.LOG
if errorlevel 1 goto stop
LINK4 /NOE /NOD @WINVIEW.RSP >>BUILD.LOG
if errorlevel 1 goto stop
CL /nologo /G0 /Gw /AS /W3 /Os /c APPCHK.C >>BUILD.LOG
if errorlevel 1 goto stop
LINK4 /NOE /NOD APPCHK.OBJ,APPCHK.EXE,,LIBW+SLIBCEW,APPCHK.DEF >>BUILD.LOG
if errorlevel 1 goto stop
echo PASS >>BUILD.LOG
:stop
exit
