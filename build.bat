@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
g++ -std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude src\*.cpp -o build\route.exe
if errorlevel 1 exit /b %errorlevel%
