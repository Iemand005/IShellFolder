// Shared by the DLL and the app
#pragma once
#include <windows.h>
#include <shlobj.h>

#define CLSID_TEXT L"{7B1E4C2A-9D3F-4E8B-A6C1-5F0D2B8E9A47}"
#define CLSID_KEY L"Software\\Classes\\CLSID\\" CLSID_TEXT
#define INI_SECTION L"HelloFolder"

// desktop.ini:  [HelloFolder]  Mode=Full | Default | Custom
// Custom mode reads one key per pane: 1 = show, 0 = hide
struct PaneInfo { const GUID* id; const WCHAR* key; const WCHAR* label; };
static const PaneInfo PANES[] = {
    { &EP_NavPane,           L"NavPane",      L"Navigation pane" },
    { &EP_Commands,          L"Commands",     L"Command module" },
    { &EP_Commands_Organize, L"Organize",     L"Organize commands" },
    { &EP_Commands_View,     L"ViewCommands", L"View commands" },
    { &EP_DetailsPane,       L"DetailsPane",  L"Details pane" },
    { &EP_PreviewPane,       L"PreviewPane",  L"Preview pane" },
    { &EP_QueryPane,         L"QueryPane",    L"Query pane" },
    { &EP_AdvQueryPane,      L"AdvQueryPane", L"Advanced query pane" },
    { &EP_StatusBar,         L"StatusBar",    L"Status bar" },
    { &EP_Ribbon,            L"Ribbon",       L"Ribbon / command bar" },
};
static const int PANE_COUNT = ARRAYSIZE(PANES);
