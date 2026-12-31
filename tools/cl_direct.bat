@echo off
set VSLANG=1033
call "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /nologo /c /std:c++20 /EHsc /utf-8 /W4 /permissive- /MD /DNDEBUG /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I "%CD%\src" /I "%CD%\resources" /Fo:"%CD%\build\release\obj\\" %*
