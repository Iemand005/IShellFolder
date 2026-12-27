// ShellViewManager.exe: drop a folder to enable/disable the view; install/uninstall the DLL.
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
enum { ID_INSTALL = 100, ID_UNINSTALL, ID_ENABLE, ID_DISABLE, ID_MODE, ID_PANE = 200 };
static HWND g_main, g_status, g_drop, g_mode, g_enable, g_panes[PANE_COUNT];
static bool g_custom[PANE_COUNT];   // remembered Custom choices
static HFONT g_font;

static void Msg(const std::wstring& t, UINT f = MB_ICONINFORMATION) { MessageBoxW(g_main, t.c_str(), TITLE, f); }

static std::wstring InstallDir() {
    WCHAR pf[MAX_PATH] = L"";
    SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf);
    return std::wstring(pf) + L"\\HelloFolder";
}
static bool IsInstalled() {
    HKEY k;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, CLSID_KEY, 0, KEY_READ | KEY_WOW64_64KEY, &k)) return false;
    RegCloseKey(k);
    return true;
}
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
    std::wstring src = std::wstring(self) + L"\\HelloFolder.dll";
    std::wstring dir = InstallDir(), dst = dir + L"\\HelloFolder.dll";
    if (!PathFileExistsW(src.c_str())) return false;
    CreateDirectoryW(dir.c_str(), nullptr);
    RetireDll(dst);
    return CopyFileW(src.c_str(), dst.c_str(), FALSE) && CallDll(dst, "DllRegisterServer");
}
static bool DoUninstall() {
    LSTATUS s = RegDeleteTreeW(HKEY_LOCAL_MACHINE, CLSID_KEY);
    if (s != ERROR_SUCCESS && s != ERROR_FILE_NOT_FOUND) return false;
    RetireDll(InstallDir() + L"\\HelloFolder.dll");
    return true;
}
static void RunElevated(const WCHAR* arg) {
    // Remove any old per-user registration, which would override the new one
    RegDeleteTreeW(HKEY_CURRENT_USER, CLSID_KEY);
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
    if (code) Msg(L"That failed. For install, keep HelloFolder.dll next to this EXE.", MB_ICONERROR);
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
static std::wstring Apply(const std::wstring& folder) {
    DWORD attrs = GetFileAttributesW(folder.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) return L"Not a folder: " + folder;
    if (IsProtected(folder)) return L"Protected folder, skipped: " + folder;

    std::wstring ini = folder + L"\\desktop.ini";
    bool exists = PathFileExistsW(ini.c_str()) != FALSE, ours = false;
    if (exists) {
        WCHAR clsid[64];
        GetPrivateProfileStringW(L".ShellClassInfo", L"CLSID", L"", clsid, 64, ini.c_str());
        ours = !lstrcmpiW(clsid, CLSID_TEXT);
        if (!ours) return L"Has its own desktop.ini, left alone: " + folder;
    }

    if (Button_GetCheck(g_enable) != BST_CHECKED) {
        if (!ours) return L"Was not enabled: " + folder;
        SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(ini.c_str())) return L"Could not delete desktop.ini: " + folder;
        SetFileAttributesW(folder.c_str(), attrs & ~FILE_ATTRIBUTE_READONLY);
    } else {
        if (!IsInstalled()) return L"Install the extension first.";
        if (exists) SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_NORMAL);
        const WCHAR* modes[] = { L"Full", L"Default", L"Custom" };
        int m = ComboBox_GetCurSel(g_mode);
        bool ok = WritePrivateProfileStringW(L".ShellClassInfo", L"CLSID", CLSID_TEXT, ini.c_str())
               && WritePrivateProfileStringW(INI_SECTION, L"Mode", modes[m], ini.c_str());
        if (ok && m == 2)
            for (int i = 0; i < PANE_COUNT; i++)
                WritePrivateProfileStringW(INI_SECTION, PANES[i].key, g_custom[i] ? L"1" : L"0", ini.c_str());
        SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
        if (!ok) return L"Could not write desktop.ini: " + folder;
        SetFileAttributesW(folder.c_str(), attrs | FILE_ATTRIBUTE_READONLY);
    }
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, folder.c_str(), nullptr);
    return (Button_GetCheck(g_enable) == BST_CHECKED ? L"Enabled: " : L"Disabled: ") + folder;
}

// ---------- UI ----------
static void SyncPanes() {
    int m = ComboBox_GetCurSel(g_mode);
    for (int i = 0; i < PANE_COUNT; i++) {
        EnableWindow(g_panes[i], m == 2);
        Button_SetCheck(g_panes[i], (m == 1 || (m == 2 && g_custom[i])) ? BST_CHECKED : BST_UNCHECKED);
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
        g_drop = Make(L"STATIC", L"Drop folders here", SS_CENTER | SS_CENTERIMAGE | WS_BORDER, 16, 52, 382, 90, 0);
        g_enable = Make(L"BUTTON", L"Enable view", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 16, 154, 110, 22, ID_ENABLE);
        Make(L"BUTTON", L"Disable view", BS_AUTORADIOBUTTON, 136, 154, 110, 22, ID_DISABLE);
        Button_SetCheck(g_enable, BST_CHECKED);
        Make(L"STATIC", L"Mode:", WS_GROUP, 16, 190, 40, 20, 0);
        g_mode = Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 60, 186, 130, 120, ID_MODE);
        for (const WCHAR* m : { L"Full", L"Default", L"Custom" }) ComboBox_AddString(g_mode, m);
        ComboBox_SetCurSel(g_mode, 0);
        Make(L"STATIC", L"Checked = show (editable in Custom mode)", 0, 16, 220, 380, 18, 0);
        for (int i = 0; i < PANE_COUNT; i++) {
            g_custom[i] = true;
            g_panes[i] = Make(L"BUTTON", PANES[i].label, BS_AUTOCHECKBOX | WS_TABSTOP,
                16 + (i % 2) * 196, 244 + (i / 2) * 26, 188, 22, ID_PANE + i);
        }
        SyncPanes();
        UpdateStatus();
        DragAcceptFiles(h, TRUE);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_INSTALL && HIWORD(wp) == BN_CLICKED) RunElevated(L"/install");
        else if (id == ID_UNINSTALL && HIWORD(wp) == BN_CLICKED) RunElevated(L"/uninstall");
        else if (id == ID_MODE && HIWORD(wp) == CBN_SELCHANGE) SyncPanes();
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
    RECT r = { 0, 0, 414, 388 };
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowExW(0, wc.lpszClassName, TITLE, style, CW_USEDEFAULT, CW_USEDEFAULT,
        r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(w, show);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
        if (!IsDialogMessageW(w, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
