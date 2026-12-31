@echo off
cd /d "%~dp0.."
call tools\cl_direct.bat src\app\Ui.cpp src\app\App.cpp src\app\AppRender.cpp src\app\AppScenes.cpp src\app\AppBoard.cpp src\app\AppTiles.cpp src\app\AppOverlays.cpp src\audio\Audio.cpp src\main.cpp src\game\Engine.cpp
if errorlevel 1 exit /b 1
call tools\link_direct.bat
