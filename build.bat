@echo off
cd /d "%~dp0"
setlocal EnableDelayedExpansion
where g++ >nul 2>nul || (echo Khong tim thay g++ trong PATH. Hay cai MinGW-w64 va them vao PATH. & exit /b 1)
if not exist build mkdir build
set "FLAGS=-std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude -Itests"
if defined CI set "FLAGS=%FLAGS% -Werror"

g++ %FLAGS% -Igfx -DDIGP_GRAPHICS src\*.cpp gfx\graphics_gdi.cpp -o build\route.exe -lgdiplus -lgdi32 -luser32 -static-libgcc -static-libstdc++
if errorlevel 1 exit /b 1

set "TEST_SOURCES="
for %%F in (src\*.cpp) do (
  if /I not "%%~nxF"=="main.cpp" set "TEST_SOURCES=!TEST_SOURCES! "%%F""
)
g++ %FLAGS% !TEST_SOURCES! tests\*.cpp -o build\tests.exe -static-libgcc -static-libstdc++
if errorlevel 1 exit /b 1

g++ %FLAGS% !TEST_SOURCES! bench\bench.cpp -o build\bench.exe -static-libgcc -static-libstdc++
if errorlevel 1 exit /b 1
