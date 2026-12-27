// ShellViewManager.exe: drop a folder to enable/disable the view; install/uninstall the DLLs.
// Runs as a normal user (so drag and drop works) and elevates only for install/uninstall.
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <string>
#include "../Common.h"
#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

static const WCHAR* TITLE = L"Shell View Manager";
enum { ID_INSTALL = 100, ID_UNINSTALL, ID_ENABLE, ID_DISABLE, ID_MODE, ID_FULL, ID_VIEW, ID_RESTART, ID_PANE = 200 };
static HWND g_main, g_status, g_drop, g_view, g_mode, g_enable, g_full, g_panes[PANE_COUNT];
static bool g_custom[PANE_COUNT];   // remembered Custom choices
static HFONT g_font;

static void Msg(const std::wstring& t, UINT f = MB_ICONINFORMATION) { MessageBoxW(g_main, t.c_str(), TITLE, f); }

static std::wstring InstallDir() {
    WCHAR pf[MAX_PATH] = L"";
    SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf);
    return std::wstring(pf) + L"\\HelloFolder";
}
static bool RegKeyExists(HKEY root, PCWSTR key) {
    HKEY k;
    if (RegOpenKeyExW(root, key, 0, KEY_READ | KEY_WOW64_64KEY, &k)) return false;
    RegCloseKey(k);
    return true;
}
static PCWSTR CurrentClsidKey() { return ComboBox_GetCurSel(g_view) == 1 ? WEBVIEW2_CLSID_KEY : CLSID_KEY; }
static PCWSTR CurrentClsidText() { return ComboBox_GetCurSel(g_view) == 1 ? WEBVIEW2_CLSID_TEXT : CLSID_TEXT; }
static bool IsWebView2View() { return ComboBox_GetCurSel(g_view) == 1; }
static bool IsInstalled() { return RegKeyExists(HKEY_LOCAL_MACHINE, CurrentClsidKey()); }
static bool IsPanelInstalled() { return RegKeyExists(HKEY_LOCAL_MACHINE, PANEL_KEY); }
static void UpdateStatus() {
    SetWindowTextW(g_status, IsInstalled() ? L"Extension: installed" : L"Extension: NOT installed");
}

// ---------- elevated work ----------
static bool CallDll(const std::wstring& path, const char* name) {
    HMODULE dll = LoadLibraryW(path.c_str());
    if (!dll) return false;
    typedef HRESULT (STDAPICALLTYPE *Fn)();
    Fn fn = (Fn)(void*)GetProcAddress(dll, name);
    bool ok = fn && SUCCEEDED(fn());
    FreeLibrary(dll);
    return ok;
}
// A loaded DLL cannot be overwritten, but it can be renamed out of the way
static void RetireDll(const std::wstring& dll) {
    if (!PathFileExistsW(dll.c_str()) || DeleteFileW(dll.c_str())) return;
    std::wstring old = dll + L"." + std::to_wstring(GetTickCount()) + L".old";
    if (MoveFileExW(dll.c_str(), old.c_str(), 0))
        MoveFileExW(old.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
}
static bool DoInstall() {
    WCHAR self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    PathRemoveFileSpecW(self);
    std::wstring dir = InstallDir();
    std::wstring srcFolder = std::wstring(self) + L"\\HelloFolder.dll";
    std::wstring srcPanel = std::wstring(self) + L"\\HelloPanel.dll";
    std::wstring srcWebView2 = std::wstring(self) + L"\\WebView2Folder.dll";
    std::wstring srcLoader = std::wstring(self) + L"\\WebView2Loader.dll";
    std::wstring dstFolder = dir + L"\\HelloFolder.dll";
    std::wstring dstPanel = dir + L"\\HelloPanel.dll";
    std::wstring dstWebView2 = dir + L"\\WebView2Folder.dll";
    std::wstring dstLoader = dir + L"\\WebView2Loader.dll";
    if (!PathFileExistsW(srcFolder.c_str()) || !PathFileExistsW(srcPanel.c_str())
        || !PathFileExistsW(srcWebView2.c_str()) || !PathFileExistsW(srcLoader.c_str())) return false;
    CreateDirectoryW(dir.c_str(), nullptr);
    RetireDll(dstFolder);
    RetireDll(dstPanel);
    RetireDll(dstWebView2);
    RetireDll(dstLoader);
    return CopyFileW(srcFolder.c_str(), dstFolder.c_str(), FALSE)
        && CopyFileW(srcPanel.c_str(), dstPanel.c_str(), FALSE)
        && CopyFileW(srcWebView2.c_str(), dstWebView2.c_str(), FALSE)
        && CopyFileW(srcLoader.c_str(), dstLoader.c_str(), FALSE)
        && CallDll(dstFolder, "DllRegisterServer")
        && CallDll(dstPanel, "DllRegisterServer")
        && CallDll(dstWebView2, "DllRegisterServer");
}
static bool DelTree(PCWSTR key) {
    LSTATUS s = RegDeleteTreeW(HKEY_LOCAL_MACHINE, key);
    return s == ERROR_SUCCESS || s == ERROR_FILE_NOT_FOUND;
}
static bool DoUninstall() {
    bool ok = DelTree(CLSID_KEY) && DelTree(WEBVIEW2_CLSID_KEY) && DelTree(PANEL_KEY) && DelTree(PROVIDER_KEY) && DelTree(PANEL_NAMESPACE_KEY);
    HKEY k;
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, APPROVED_KEY, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, &k)) {
        RegDeleteValueW(k, PANEL_CLSID_TEXT);
        RegCloseKey(k);
    }
    RetireDll(InstallDir() + L"\\HelloFolder.dll");
    RetireDll(InstallDir() + L"\\HelloPanel.dll");
    RetireDll(InstallDir() + L"\\WebView2Folder.dll");
    RetireDll(InstallDir() + L"\\WebView2Loader.dll");
    return ok;
}
static void RunElevated(const WCHAR* arg) {
    // Remove any old per-user registration, which would override the new one
    RegDeleteTreeW(HKEY_CURRENT_USER, CLSID_KEY);
    RegDeleteTreeW(HKEY_CURRENT_USER, WEBVIEW2_CLSID_KEY);
    WCHAR self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    SHELLEXECUTEINFOW si = { sizeof(si) };
    si.fMask = SEE_MASK_NOCLOSEPROCESS;
    si.hwnd = g_main;
    si.lpVerb = L"runas";
    si.lpFile = self;
    si.lpParameters = arg;
    si.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&si) || !si.hProcess) return;   // UAC cancelled
    WaitForSingleObject(si.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(si.hProcess, &code);
    CloseHandle(si.hProcess);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    UpdateStatus();
    if (code) Msg(L"That failed. For install, keep HelloFolder.dll and HelloPanel.dll next to this EXE.", MB_ICONERROR);
    else Msg(L"Done. If Explorer already had the old DLL loaded, restart Explorer.");
}

// ---------- folder work ----------
static bool IsProtected(const std::wstring& p) {
    if (PathIsRootW(p.c_str())) return true;
    WCHAR win[MAX_PATH];
    GetWindowsDirectoryW(win, MAX_PATH);
    if (!lstrcmpiW(p.c_str(), win) || PathIsPrefixW(win, p.c_str())) return true;
    const int ids[] = { CSIDL_PROFILE, CSIDL_DESKTOPDIRECTORY, CSIDL_PERSONAL,
        CSIDL_PROGRAM_FILES, CSIDL_PROGRAM_FILESX86, CSIDL_APPDATA, CSIDL_LOCAL_APPDATA };
    for (int id : ids) {
        WCHAR k[MAX_PATH];
        if (SHGetFolderPathW(nullptr, id, nullptr, 0, k) == S_OK && !lstrcmpiW(p.c_str(), k)) return true;
    }
    return false;
}
static std::wstring TrimPath(std::wstring p) {
    while (p.size() > 3 && (p.back() == L'\\' || p.back() == L'/')) p.pop_back();
    return p;
}
static bool EndsWithNoCase(const std::wstring& s, const std::wstring& tail) {
    if (s.size() < tail.size()) return false;
    return _wcsicmp(s.c_str() + s.size() - tail.size(), tail.c_str()) == 0;
}
static void SplitPath(const std::wstring& p, std::wstring& parent, std::wstring& name) {
    size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos) { parent.clear(); name = p; }
    else { parent = p.substr(0, pos); name = p.substr(pos + 1); }
}
static bool IsOurIni(const std::wstring& ini) {
    WCHAR clsid[64];
    GetPrivateProfileStringW(L".ShellClassInfo", L"CLSID", L"", clsid, 64, ini.c_str());
    return !lstrcmpiW(clsid, CLSID_TEXT) || !lstrcmpiW(clsid, WEBVIEW2_CLSID_TEXT);
}
static std::wstring Apply(std::wstring folder) {
    folder = TrimPath(folder);
    DWORD attrs = GetFileAttributesW(folder.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) return L"Not a folder: " + folder;
    if (IsProtected(folder)) return L"Protected folder, skipped: " + folder;

    // A folder whose name ends with our Control Panel CLSID is in Full Explorer mode.
    std::wstring parent, name;
    SplitPath(folder, parent, name);
    const std::wstring suffix = PANEL_SUFFIX;
    bool fullNow = EndsWithNoCase(name, suffix) && name.size() > suffix.size();
    std::wstring base = fullNow ? parent + L"\\" + name.substr(0, name.size() - suffix.size()) : folder;
    if (fullNow && IsProtected(base)) return L"Protected folder, skipped: " + base;

    bool wantEnable = Button_GetCheck(g_enable) == BST_CHECKED;
    bool wantFull = wantEnable && Button_GetCheck(g_full) == BST_CHECKED;

    std::wstring ini = base + L"\\desktop.ini";
    bool iniExists = PathFileExistsW(ini.c_str()) != FALSE;
    bool ours = iniExists && IsOurIni(ini);
    if (iniExists && !ours) return L"Has its own desktop.ini, left alone: " + base;

    if (wantFull) {
        if (!IsPanelInstalled()) return L"Install the extension first.";
        if (iniExists) {
            DWORD a = GetFileAttributesW(base.c_str());
            SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_NORMAL);
            if (!DeleteFileW(ini.c_str())) return L"Could not delete desktop.ini: " + base;
            SetFileAttributesW(base.c_str(), a & ~FILE_ATTRIBUTE_READONLY);
        }
        std::wstring target = base + PANEL_SUFFIX;
        if (!fullNow) {
            if (PathFileExistsW(target.c_str())) return L"Target already exists: " + target;
            if (!MoveFileExW(base.c_str(), target.c_str(), 0)) return L"Could not rename folder: " + base;
            SHChangeNotify(SHCNE_RENAMEFOLDER, SHCNF_PATHW, base.c_str(), target.c_str());
        }
        return L"Full Explorer: " + target;
    }

    // Folder view or disabled: the folder uses its plain name.
    if (fullNow) {
        if (PathFileExistsW(base.c_str())) return L"Target already exists: " + base;
        if (!MoveFileExW(folder.c_str(), base.c_str(), 0)) return L"Could not rename folder: " + folder;
        SHChangeNotify(SHCNE_RENAMEFOLDER, SHCNF_PATHW, folder.c_str(), base.c_str());
        folder = base;
        iniExists = false;
    }

    if (!wantEnable) {
        if (!iniExists) return L"Was not enabled: " + folder;
        DWORD a = GetFileAttributesW(folder.c_str());
        SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(ini.c_str())) return L"Could not delete desktop.ini: " + folder;
        SetFileAttributesW(folder.c_str(), a & ~FILE_ATTRIBUTE_READONLY);
        SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, folder.c_str(), nullptr);
        return L"Disabled: " + folder;
    }

    if (!IsInstalled()) return L"Install the extension first.";
    DWORD a = GetFileAttributesW(folder.c_str());
    if (iniExists) SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_NORMAL);
    bool ok = WritePrivateProfileStringW(L".ShellClassInfo", L"CLSID", CurrentClsidText(), ini.c_str());
    if (ok && !IsWebView2View()) {
        const WCHAR* modes[] = { L"Full", L"Default", L"Custom" };
        int m = ComboBox_GetCurSel(g_mode);
        ok = WritePrivateProfileStringW(INI_SECTION, L"Mode", modes[m], ini.c_str());
        if (ok && m == 2)
            for (int i = 0; i < PANE_COUNT; i++)
                WritePrivateProfileStringW(INI_SECTION, PANES[i].key, g_custom[i] ? L"1" : L"0", ini.c_str());
    }
    SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
    if (!ok) return L"Could not write desktop.ini: " + folder;
    SetFileAttributesW(folder.c_str(), a | FILE_ATTRIBUTE_READONLY);
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, folder.c_str(), nullptr);
    return L"Enabled: " + folder;
}

static void RestartExplorer() {
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    WCHAR cmd[] = L"taskkill /F /IM explorer.exe";
    if (CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    Sleep(500);
    ShellExecuteW(nullptr, L"open", L"explorer.exe", nullptr, nullptr, SW_SHOWNORMAL);
}

// ---------- UI ----------
static void SyncPanes() {
    bool webview = IsWebView2View();
    if (webview) Button_SetCheck(g_full, BST_UNCHECKED);
    bool full = !webview && Button_GetCheck(g_full) == BST_CHECKED;
    EnableWindow(g_full, !webview);
    EnableWindow(g_mode, !webview && !full);
    int m = ComboBox_GetCurSel(g_mode);
    for (int i = 0; i < PANE_COUNT; i++) {
        EnableWindow(g_panes[i], !webview && !full && m == 2);
        Button_SetCheck(g_panes[i], (!webview && (m == 1 || (m == 2 && g_custom[i]))) ? BST_CHECKED : BST_UNCHECKED);
    }
}
static HWND Make(const WCHAR* cls, const WCHAR* text, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
        g_main, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_main = h;
        g_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        g_status = Make(L"STATIC", L"", 0, 16, 18, 180, 20, 0);
        Make(L"BUTTON", L"Install", WS_TABSTOP, 210, 12, 90, 28, ID_INSTALL);
        Make(L"BUTTON", L"Uninstall", WS_TABSTOP, 308, 12, 90, 28, ID_UNINSTALL);
        Make(L"STATIC", L"View:", 0, 16, 48, 40, 20, 0);
        g_view = Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 60, 44, 130, 120, ID_VIEW);
        ComboBox_AddString(g_view, L"Hello Folder");
        ComboBox_AddString(g_view, L"WebView2 Folder");
        ComboBox_SetCurSel(g_view, 0);
        Make(L"BUTTON", L"Restart Explorer", WS_TABSTOP, 210, 44, 188, 28, ID_RESTART);
        g_drop = Make(L"STATIC", L"Drop folders here", SS_CENTER | SS_CENTERIMAGE | WS_BORDER, 16, 76, 382, 90, 0);
        g_enable = Make(L"BUTTON", L"Enable view", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 16, 178, 110, 22, ID_ENABLE);
        Make(L"BUTTON", L"Disable view", BS_AUTORADIOBUTTON, 136, 178, 110, 22, ID_DISABLE);
        Button_SetCheck(g_enable, BST_CHECKED);
        Make(L"STATIC", L"Mode:", WS_GROUP, 16, 214, 40, 20, 0);
        g_mode = Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 60, 210, 130, 120, ID_MODE);
        for (const WCHAR* m : { L"Full", L"Default", L"Custom" }) ComboBox_AddString(g_mode, m);
        ComboBox_SetCurSel(g_mode, 0);
        g_full = Make(L"BUTTON", L"Full Explorer takeover", BS_AUTOCHECKBOX | WS_TABSTOP, 210, 210, 190, 22, ID_FULL);
        Make(L"STATIC", L"Checked = show (editable in Custom mode)", 0, 16, 244, 380, 18, 0);
        for (int i = 0; i < PANE_COUNT; i++) {
            g_custom[i] = true;
            g_panes[i] = Make(L"BUTTON", PANES[i].label, BS_AUTOCHECKBOX | WS_TABSTOP,
                16 + (i % 2) * 196, 268 + (i / 2) * 26, 188, 22, ID_PANE + i);
        }
        SyncPanes();
        UpdateStatus();
        DragAcceptFiles(h, TRUE);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_INSTALL && HIWORD(wp) == BN_CLICKED) RunElevated(L"/install");
        else if (id == ID_UNINSTALL && HIWORD(wp) == BN_CLICKED) RunElevated(L"/uninstall");
        else if (id == ID_VIEW && HIWORD(wp) == CBN_SELCHANGE) { SyncPanes(); UpdateStatus(); }
        else if (id == ID_RESTART && HIWORD(wp) == BN_CLICKED) RestartExplorer();
        else if (id == ID_MODE && HIWORD(wp) == CBN_SELCHANGE) SyncPanes();
        else if (id == ID_FULL && HIWORD(wp) == BN_CLICKED) SyncPanes();
        else if (id >= ID_PANE && id < ID_PANE + PANE_COUNT)
            g_custom[id - ID_PANE] = Button_GetCheck(g_panes[id - ID_PANE]) == BST_CHECKED;
        return 0;
    }
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wp;
        std::wstring report;
        UINT n = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < n; i++) {
            WCHAR path[MAX_PATH];
            if (DragQueryFileW(drop, i, path, MAX_PATH)) report += Apply(path) + L"\n";
        }
        DragFinish(drop);
        Msg(report + L"\nClose and reopen the folder to see changes.");
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int show) {
    if (!lstrcmpiW(cmd, L"/install")) return DoInstall() ? 0 : 1;
    if (!lstrcmpiW(cmd, L"/uninstall")) return DoUninstall() ? 0 : 1;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"ShellViewManager";
    RegisterClassW(&wc);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = { 0, 0, 414, 412 };
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowExW(0, wc.lpszClassName, TITLE, style, CW_USEDEFAULT, CW_USEDEFAULT,
        r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(w, show);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(w, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
