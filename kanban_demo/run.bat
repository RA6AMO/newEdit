@echo off
chcp 65001 >nul
set "PATH=C:\Qt\6.9.2\mingw_64\bin;%PATH%"
start "" "%~dp0build\kanban_demo.exe"
