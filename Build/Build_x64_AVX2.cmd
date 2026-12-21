@echo off
REM Build x64 with AVX2 Optimizations
REM Usage: Build_x64_AVX2.cmd [Release]  (the solution has no Debug_AVX2 configuration)
REM Note: Output goes to Bin\Release_AVX2_x64_v145\

setlocal
set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Release

powershell -ExecutionPolicy Bypass -File "%~dp0scripts\Build.ps1" -Platform x64_AVX2 -Configuration %CONFIG%
