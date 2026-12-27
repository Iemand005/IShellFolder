// Shared by the DLL and the app
#pragma once
#include <windows.h>
#include <shlobj.h>

#define CLSID_TEXT L"{7B1E4C2A-9D3F-4E8B-A6C1-5F0D2B8E9A47}"
#define CLSID_KEY L"Software\\Classes\\CLSID\\" CLSID_TEXT

// Control Panel page: full Explorer takeover that hosts the same Win32 view
#define PANEL_CLSID_TEXT L"{DFAE6816-6649-4424-9FB6-12F4068B4F95}"
#define PROVIDER_CLSID_TEXT L"{28D60528-EBFB-451F-8CFE-47A84121BA50}"
#define PANEL_KEY L"Software\\Classes\\CLSID\\" PANEL_CLSID_TEXT
#define PROVIDER_KEY L"Software\\Classes\\CLSID\\" PROVIDER_CLSID_TEXT
#define PANEL_SUFFIX L"." PANEL_CLSID_TEXT
#define PANEL_NAMESPACE_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ControlPanel\\NameSpace\\" PANEL_CLSID_TEXT
#define APPROVED_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Approved"

// WebView2 folder view
#define WEBVIEW2_CLSID_TEXT L"{9F8E7D6C-5B4A-3210-9876-543210FEDCBA}"
#define WEBVIEW2_CLSID_KEY L"Software\\Classes\\CLSID\\" WEBVIEW2_CLSID_TEXT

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
