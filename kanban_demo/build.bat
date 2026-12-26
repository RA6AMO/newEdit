@echo off
chcp 65001 >nul
set "PATH=C:\msys64\mingw64\bin;C:\Qt\6.9.2\mingw_64\bin;%PATH%"

cmake -S "%~dp0." -B "%~dp0build" -G "MinGW Makefiles" ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH=C:/Qt/6.9.2/mingw_64 ^
  -DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe ^
  -DCMAKE_MAKE_PROGRAM=C:/msys64/mingw64/bin/mingw32-make.exe
if errorlevel 1 goto :error

cmake --build "%~dp0build" -j 8
if errorlevel 1 goto :error

echo.
echo Сборка готова: build\kanban_demo.exe
goto :eof

:error
echo.
echo Сборка не удалась.
exit /b 1
