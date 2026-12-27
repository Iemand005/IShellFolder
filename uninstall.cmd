@echo off
set "F=%USERPROFILE%\Desktop\HelloDemo"
attrib -r "%F%"
attrib -h -s "%F%\desktop.ini"
del "%F%\desktop.ini"
rmdir "%F%"
regsvr32 /s /u "%~dp0HelloFolder.dll"
echo Restart Explorer before deleting or rebuilding the DLL.
