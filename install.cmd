@echo off
regsvr32 /s "%~dp0HelloFolder.dll" || (echo Registration failed & exit /b 1)
set "F=%USERPROFILE%\Desktop\HelloDemo"
mkdir "%F%" 2>nul
attrib -h -s "%F%\desktop.ini" >nul 2>&1
> "%F%\desktop.ini" echo [.ShellClassInfo]
>> "%F%\desktop.ini" echo CLSID={7B1E4C2A-9D3F-4E8B-A6C1-5F0D2B8E9A47}
attrib +h +s "%F%\desktop.ini"
attrib +r "%F%"
echo Open %F%
