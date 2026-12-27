@echo off
rem Run from "x64 Native Tools Command Prompt for VS"
cd /d "%~dp0"
cl /nologo /LD /MT /EHsc /W3 /DUNICODE /D_UNICODE HelloFolder.cpp /link /DEF:HelloFolder.def user32.lib gdi32.lib ole32.lib shell32.lib advapi32.lib uuid.lib
