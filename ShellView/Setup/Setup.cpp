// Install.exe: pick a folder to give it the custom view; pick it again to undo.
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <string>

#define CLSID_TEXT L"{E6CA0CCF-F12D-43BE-BB37-7DF77D862E02}"
static const WCHAR* TITLE = L"Hello Folder";

static int Msg(const std::wstring& text, UINT flags = MB_ICONINFORMATION) {
    return MessageBoxW(nullptr, text.c_str(), TITLE, flags);
}

static std::wstring PickFolder() {
    BROWSEINFOW bi = {};
    bi.lpszTitle = L"Pick a folder. Its normal file list will be replaced by the Win32 view "
                   L"(files stay on disk). Pick a converted folder to restore it.";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    WCHAR path[MAX_PATH] = L"";
    if (pidl) { SHGetPathFromIDListW(pidl, path); CoTaskMemFree(pidl); }
    return path;
}

static bool IsProtected(const std::wstring& p) {
    if (PathIsRootW(p.c_str())) return true;
    WCHAR win[MAX_PATH];
    GetWindowsDirectoryW(win, MAX_PATH);
    if (!lstrcmpiW(p.c_str(), win) || PathIsPrefixW(win, p.c_str())) return true;
    const int ids[] = { CSIDL_PROFILE, CSIDL_DESKTOPDIRECTORY, CSIDL_PERSONAL,
        CSIDL_PROGRAM_FILES, CSIDL_PROGRAM_FILESX86, CSIDL_APPDATA, CSIDL_LOCAL_APPDATA };
    for (int id : ids) {
        WCHAR k[MAX_PATH];
        if (SHGetFolderPathW(nullptr, id, nullptr, 0, k) == S_OK && !lstrcmpiW(p.c_str(), k))
            return true;
    }
    return false;
}

// Copy the DLL to Program Files and register it from there
static bool InstallDll() {
    WCHAR self[MAX_PATH], pf[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    PathRemoveFileSpecW(self);
    if (SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf) != S_OK) return false;
    std::wstring dir = std::wstring(pf) + L"\\HelloFolder";
    CreateDirectoryW(dir.c_str(), nullptr);
    std::wstring src = std::wstring(self) + L"\\HelloFolder.dll";
    std::wstring dst = dir + L"\\HelloFolder.dll";
    // If Explorer has the old copy locked, keep using it
    if (!CopyFileW(src.c_str(), dst.c_str(), FALSE) && !PathFileExistsW(dst.c_str())) return false;

    HMODULE dll = LoadLibraryW(dst.c_str());
    if (!dll) return false;
    typedef HRESULT (STDAPICALLTYPE *Reg)();
    Reg reg = (Reg)(void*)GetProcAddress(dll, "DllRegisterServer");
    bool ok = reg && SUCCEEDED(reg());
    FreeLibrary(dll);
    return ok;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::wstring folder = PickFolder();
    if (folder.empty()) return 0;
    if (IsProtected(folder)) { Msg(L"That is a system or main user folder. Pick another one.", MB_ICONWARNING); return 1; }

    std::wstring ini = folder + L"\\desktop.ini";
    if (PathFileExistsW(ini.c_str())) {
        WCHAR clsid[64];
        GetPrivateProfileStringW(L".ShellClassInfo", L"CLSID", L"", clsid, 64, ini.c_str());
        if (lstrcmpiW(clsid, CLSID_TEXT)) {
            Msg(L"This folder already has its own desktop.ini, so it was left alone.", MB_ICONWARNING);
            return 1;
        }
        if (Msg(L"This folder is already converted. Restore it?", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
        SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(ini.c_str())) { Msg(L"Could not delete desktop.ini.", MB_ICONERROR); return 1; }
        SetFileAttributesW(folder.c_str(), GetFileAttributesW(folder.c_str()) & ~FILE_ATTRIBUTE_READONLY);
        SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, folder.c_str(), nullptr);
        Msg(L"Restored. Close and reopen the folder.");
        return 0;
    }

    if (!InstallDll()) { Msg(L"Could not install HelloFolder.dll. Keep it next to Install.exe.", MB_ICONERROR); return 1; }
    if (!WritePrivateProfileStringW(L".ShellClassInfo", L"CLSID", CLSID_TEXT, ini.c_str())) {
        Msg(L"Could not write desktop.ini.", MB_ICONERROR); return 1;
    }
    SetFileAttributesW(ini.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
    SetFileAttributesW(folder.c_str(), GetFileAttributesW(folder.c_str()) | FILE_ATTRIBUTE_READONLY);
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, folder.c_str(), nullptr);
    Msg(L"Done. Open the folder to see the view. Run Install.exe again on it to restore it.");
    return 0;
}
