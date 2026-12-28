@echo off
rem A comment
:: Another comment
setlocal enabledelayedexpansion
set NAME=Tystie
:start
if "%NAME%"=="" goto end
for %%f in (*.txt) do (
    echo %%f %1 > nul
)
call other.bat
:end
