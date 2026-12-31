@echo off
set VSLANG=1033
set ROOT=%~dp0..
call "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%ROOT%\resources"
rc /nologo /fo "%ROOT%\build\release\app.res" app.rc
if errorlevel 1 exit /b 1
cd /d "%ROOT%"
set O=%ROOT%\build\release\obj
link /nologo /DEBUG /INCREMENTAL:NO /OUT:"%ROOT%\build\release\AnimalPop.exe" /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:"%ROOT%\resources\app.manifest" "%O%\main.obj" "%O%\Engine.obj" "%O%\Audio.obj" "%O%\Ui.obj" "%O%\App.obj" "%O%\AppRender.obj" "%O%\AppScenes.obj" "%O%\AppBoard.obj" "%O%\AppTiles.obj" "%O%\AppOverlays.obj" "%ROOT%\build\release\app.res" d2d1.lib dwrite.lib windowscodecs.lib ole32.lib user32.lib gdi32.lib shell32.lib shlwapi.lib xaudio2.lib dwmapi.lib advapi32.lib uuid.lib
