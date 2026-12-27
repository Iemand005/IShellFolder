// Minimal shell namespace extension: hosts a WebView2 control in the folder area.
// No DirectUI. Looks for index.html in the folder and opens it.
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wininet.h>
#include <wrl.h>
#include <WebView2.h>
#include <new>
#include <string>

#define CLSID_TEXT L"{9F8E7D6C-5B4A-3210-9876-543210FEDCBA}"
#define CLSID_KEY L"Software\\Classes\\CLSID\\" CLSID_TEXT

static const CLSID CLSID_WebView2Folder =
    {0x9F8E7D6C,0x5B4A,0x3210,{0x98,0x76,0x54,0x32,0x10,0xFE,0xDC,0xBA}};

#define WNDCLASS_NAME L"WebView2FolderView"

static HINSTANCE g_inst;
static LONG g_objects;

using Microsoft::WRL::Callback;

class WebView2View : public IShellView, public IFolderView {
    LONG m_ref = 1;
    HWND m_hwnd = nullptr;
    IShellBrowser* m_browser = nullptr;
    IShellFolder* m_folder = nullptr;

    ICoreWebView2Environment* m_env = nullptr;
    ICoreWebView2Controller* m_controller = nullptr;
    ICoreWebView2* m_webview = nullptr;

    static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_NCCREATE)
            SetWindowLongPtrW(h, GWLP_USERDATA,
                (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        WebView2View* self = (WebView2View*)GetWindowLongPtrW(h, GWLP_USERDATA);
        switch (msg) {
        case WM_CREATE:
            if (self) { self->m_hwnd = h; self->InitWebView(h); }
            return 0;
        case WM_SIZE:
            if (self) self->Resize(LOWORD(lp), HIWORD(lp));
            return 0;
        case WM_SETFOCUS:
            if (self && self->m_browser) self->m_browser->OnViewWindowActive(self);
            if (self && self->m_controller)
                self->m_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    void Log(const std::wstring& msg) {
        WCHAR path[MAX_PATH];
        GetTempPathW(MAX_PATH, path);
        PathAppendW(path, L"WebView2Folder.log");
        HANDLE f = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return;
        std::wstring line = msg + L"\r\n";
        DWORD w; WriteFile(f, line.c_str(), (DWORD)(line.size() * sizeof(WCHAR)), &w, nullptr);
        CloseHandle(f);
        OutputDebugStringW(line.c_str());
    }
    void ShowError(const std::wstring& msg) {
        if (!m_hwnd) return;
        RECT rc; GetClientRect(m_hwnd, &rc);
        HWND lbl = CreateWindowExW(0, L"STATIC", msg.c_str(),
            WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE,
            rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, m_hwnd, (HMENU)2, g_inst, nullptr);
        (void)lbl;
    }
    void InitWebView(HWND hwnd) {
        Log(L"InitWebView hwnd=" + std::to_wstring((long long)(LONG_PTR)hwnd));
        WCHAR userData[MAX_PATH] = {};
        DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", userData, MAX_PATH);
        if (n && n < MAX_PATH) PathAppendW(userData, L"WebView2Folder");
        CreateDirectoryW(userData, nullptr);
        Log(L"userData=" + std::wstring(userData));
        HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, userData[0] ? userData : nullptr, nullptr,
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                [this, hwnd](HRESULT r, ICoreWebView2Environment* env) -> HRESULT {
                    Log(L"env callback hr=" + std::to_wstring(r));
                    if (FAILED(r) || !env) { ShowError(L"WebView2 runtime not found or env failed"); return r; }
                    m_env = env;
                    m_env->AddRef();
                    HRESULT hr2 = m_env->CreateCoreWebView2Controller(hwnd,
                        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                            [this](HRESULT r2, ICoreWebView2Controller* controller) -> HRESULT {
                                Log(L"controller callback hr=" + std::to_wstring(r2));
                                if (FAILED(r2) || !controller) { ShowError(L"WebView2 controller failed"); return r2; }
                                m_controller = controller;
                                m_controller->AddRef();
                                ICoreWebView2* wv = nullptr;
                                m_controller->get_CoreWebView2(&wv);
                                m_webview = wv;
                                RECT rc2; GetClientRect(m_hwnd, &rc2);
                                Log(L"controller hwnd client=" + std::to_wstring(rc2.right) + L"x" + std::to_wstring(rc2.bottom));
                                m_controller->put_IsVisible(TRUE);
                                ICoreWebView2Settings* settings = nullptr;
                                if (m_webview && SUCCEEDED(m_webview->get_Settings(&settings)) && settings) {
                                    settings->put_AreDevToolsEnabled(TRUE);
                                    settings->Release();
                                }
                                ResizeView();
                                std::wstring url = ComputeIndexUrl();
                                Log(L"index url=" + (url.empty() ? std::wstring(L"<none>") : url));
                                if (!url.empty() && m_webview) m_webview->Navigate(url.c_str());
                                return S_OK;
                            }).Get());
                    Log(L"CreateCoreWebView2Controller hr=" + std::to_wstring(hr2));
                    return hr2;
                }).Get());
        Log(L"CreateCoreWebView2EnvironmentWithOptions hr=" + std::to_wstring(hr));
        if (FAILED(hr)) ShowError(L"WebView2 env call failed");
    }

    void Resize(int w, int h) {
        if (m_controller) {
            RECT rc = {0, 0, w, h};
            m_controller->put_Bounds(rc);
            m_controller->put_IsVisible(TRUE);
        }
    }
    void ResizeView() {
        if (!m_controller || !m_hwnd) return;
        RECT rc; GetClientRect(m_hwnd, &rc);
        m_controller->put_Bounds(rc);
    }

    std::wstring ComputeIndexUrl() {
        std::wstring result;
        if (!m_folder) return result;
        IPersistFolder2* pf = nullptr;
        if (SUCCEEDED(m_folder->QueryInterface(IID_IPersistFolder2, (void**)&pf)) && pf) {
            PIDLIST_ABSOLUTE pidl = nullptr;
            if (SUCCEEDED(pf->GetCurFolder(&pidl)) && pidl) {
                WCHAR path[MAX_PATH] = {};
                if (SHGetPathFromIDListW(pidl, path)) {
                    WCHAR index[MAX_PATH] = {};
                    PathCombineW(index, path, L"index.html");
                    if (PathFileExistsW(index)) {
                        WCHAR url[INTERNET_MAX_URL_LENGTH] = {};
                        DWORD len = INTERNET_MAX_URL_LENGTH;
                        if (SUCCEEDED(UrlCreateFromPathW(index, url, &len, 0)))
                            result = url;
                    }
                }
                CoTaskMemFree(pidl);
            }
            pf->Release();
        }
        return result;
    }

public:
    static void RegisterClassOnce() {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = WNDCLASS_NAME;
        RegisterClassW(&wc);
    }

    WebView2View(IShellFolder* folder) : m_folder(folder) {
        if (m_folder) m_folder->AddRef();
        InterlockedIncrement(&g_objects);
    }
    virtual ~WebView2View() {
        DestroyViewWindow();
        if (m_webview) { m_webview->Release(); m_webview = nullptr; }
        if (m_controller) { m_controller->Release(); m_controller = nullptr; }
        if (m_env) { m_env->Release(); m_env = nullptr; }
        if (m_folder) { m_folder->Release(); m_folder = nullptr; }
        InterlockedDecrement(&g_objects);
    }

    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (riid == IID_IUnknown || riid == IID_IOleWindow || riid == IID_IShellView) {
            *ppv = static_cast<IShellView*>(this);
            AddRef();
            return S_OK;
        }
        if (riid == IID_IFolderView) {
            *ppv = static_cast<IFolderView*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    IFACEMETHODIMP GetFolder(REFIID riid, void** ppv) { return m_folder ? m_folder->QueryInterface(riid, ppv) : E_FAIL; }
    IFACEMETHODIMP GetCurrentViewMode(UINT* mode) { *mode = FVM_ICON; return S_OK; }
    IFACEMETHODIMP SetCurrentViewMode(UINT) { return E_NOTIMPL; }
    IFACEMETHODIMP Item(int, PITEMID_CHILD* p) { *p = nullptr; return E_NOTIMPL; }
    IFACEMETHODIMP ItemCount(UINT, int* n) { *n = 0; return S_OK; }
    IFACEMETHODIMP Items(UINT, REFIID, void** ppv) { *ppv = nullptr; return E_NOTIMPL; }
    IFACEMETHODIMP GetSelectionMarkedItem(int*) { return E_NOTIMPL; }
    IFACEMETHODIMP GetFocusedItem(int*) { return E_NOTIMPL; }
    IFACEMETHODIMP GetItemPosition(PCUITEMID_CHILD, POINT*) { return E_NOTIMPL; }
    IFACEMETHODIMP GetSpacing(POINT*) { return E_NOTIMPL; }
    IFACEMETHODIMP GetDefaultSpacing(POINT*) { return E_NOTIMPL; }
    IFACEMETHODIMP GetAutoArrange() { return S_FALSE; }
    IFACEMETHODIMP SelectItem(int, DWORD) { return E_NOTIMPL; }
    IFACEMETHODIMP SelectAndPositionItems(UINT, PCUITEMID_CHILD_ARRAY, POINT*, DWORD) { return E_NOTIMPL; }
    IFACEMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&m_ref); }
    IFACEMETHODIMP_(ULONG) Release() {
        LONG r = InterlockedDecrement(&m_ref);
        if (!r) delete this;
        return r;
    }

    IFACEMETHODIMP GetWindow(HWND* h) { *h = m_hwnd; return m_hwnd ? S_OK : E_FAIL; }
    IFACEMETHODIMP ContextSensitiveHelp(BOOL) { return E_NOTIMPL; }

    IFACEMETHODIMP CreateViewWindow(IShellView*, LPCFOLDERSETTINGS,
            IShellBrowser* browser, RECT* rc, HWND* out) {
        *out = nullptr;
        HWND parent = nullptr;
        HRESULT hr = browser->GetWindow(&parent);
        if (FAILED(hr)) return hr;

        RegisterClassOnce();

        m_browser = browser;
        m_browser->AddRef();
        Log(L"CreateViewWindow rc=" + std::to_wstring(rc->left) + L"," + std::to_wstring(rc->top) + L"," + std::to_wstring(rc->right) + L"," + std::to_wstring(rc->bottom));
        m_hwnd = CreateWindowExW(0, WNDCLASS_NAME, L"",
            WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
            rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top,
            parent, nullptr, g_inst, this);
        if (!m_hwnd) { DestroyViewWindow(); return E_FAIL; }
        *out = m_hwnd;
        return S_OK;
    }
    IFACEMETHODIMP DestroyViewWindow() {
        if (m_hwnd) { DestroyWindow(m_hwnd); m_hwnd = nullptr; }
        if (m_browser) { m_browser->Release(); m_browser = nullptr; }
        return S_OK;
    }

    IFACEMETHODIMP TranslateAccelerator(MSG*) { return S_FALSE; }
    IFACEMETHODIMP EnableModeless(BOOL) { return S_OK; }
    IFACEMETHODIMP UIActivate(UINT) { return S_OK; }
    IFACEMETHODIMP Refresh() { return S_OK; }
    IFACEMETHODIMP GetCurrentInfo(LPFOLDERSETTINGS fs) {
        fs->ViewMode = FVM_ICON;
        fs->fFlags = 0;
        return S_OK;
    }
    IFACEMETHODIMP AddPropertySheetPages(DWORD, LPFNSVADDPROPSHEETPAGE, LPARAM) { return E_NOTIMPL; }
    IFACEMETHODIMP SaveViewState() { return S_OK; }
    IFACEMETHODIMP SelectItem(PCUITEMID_CHILD, SVSIF) { return E_NOTIMPL; }
    IFACEMETHODIMP GetItemObject(UINT, REFIID, void** ppv) { *ppv = nullptr; return E_NOINTERFACE; }
};

class WebView2Folder : public IShellFolder, public IPersistFolder2 {
    LONG m_ref = 1;
    PIDLIST_ABSOLUTE m_pidl = nullptr;
public:
    WebView2Folder() { InterlockedIncrement(&g_objects); }
    virtual ~WebView2Folder() { CoTaskMemFree(m_pidl); InterlockedDecrement(&g_objects); }

    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (riid == IID_IUnknown || riid == IID_IShellFolder)
            *ppv = static_cast<IShellFolder*>(this);
        else if (riid == IID_IPersist || riid == IID_IPersistFolder || riid == IID_IPersistFolder2)
            *ppv = static_cast<IPersistFolder2*>(this);
        else { *ppv = nullptr; return E_NOINTERFACE; }
        AddRef();
        return S_OK;
    }
    IFACEMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&m_ref); }
    IFACEMETHODIMP_(ULONG) Release() {
        LONG r = InterlockedDecrement(&m_ref);
        if (!r) delete this;
        return r;
    }

    IFACEMETHODIMP GetClassID(CLSID* id) { *id = CLSID_WebView2Folder; return S_OK; }
    IFACEMETHODIMP Initialize(PCIDLIST_ABSOLUTE pidl) {
        CoTaskMemFree(m_pidl);
        m_pidl = ILCloneFull(pidl);
        return m_pidl ? S_OK : E_OUTOFMEMORY;
    }
    IFACEMETHODIMP GetCurFolder(PIDLIST_ABSOLUTE* out) {
        *out = m_pidl ? ILCloneFull(m_pidl) : nullptr;
        return *out ? S_OK : E_FAIL;
    }

    IFACEMETHODIMP CreateViewObject(HWND, REFIID riid, void** ppv) {
        *ppv = nullptr;
        if (riid != IID_IShellView) return E_NOINTERFACE;
        WebView2View* view = new (std::nothrow) WebView2View(this);
        if (!view) return E_OUTOFMEMORY;
        HRESULT hr = view->QueryInterface(riid, ppv);
        view->Release();
        return hr;
    }
    IFACEMETHODIMP EnumObjects(HWND, SHCONTF, IEnumIDList** out) { *out = nullptr; return S_FALSE; }
    IFACEMETHODIMP ParseDisplayName(HWND, IBindCtx*, LPWSTR, ULONG*, PIDLIST_RELATIVE* p, ULONG*) {
        *p = nullptr; return E_NOTIMPL;
    }
    IFACEMETHODIMP BindToObject(PCUIDLIST_RELATIVE, IBindCtx*, REFIID, void** ppv) { *ppv = nullptr; return E_NOTIMPL; }
    IFACEMETHODIMP BindToStorage(PCUIDLIST_RELATIVE, IBindCtx*, REFIID, void** ppv) { *ppv = nullptr; return E_NOTIMPL; }
    IFACEMETHODIMP CompareIDs(LPARAM, PCUIDLIST_RELATIVE, PCUIDLIST_RELATIVE) { return E_NOTIMPL; }
    IFACEMETHODIMP GetAttributesOf(UINT, PCUITEMID_CHILD_ARRAY, SFGAOF* attrs) { *attrs = 0; return S_OK; }
    IFACEMETHODIMP GetUIObjectOf(HWND, UINT, PCUITEMID_CHILD_ARRAY, REFIID, UINT*, void** ppv) {
        *ppv = nullptr; return E_NOINTERFACE;
    }
    IFACEMETHODIMP GetDisplayNameOf(PCUITEMID_CHILD, SHGDNF, STRRET*) { return E_NOTIMPL; }
    IFACEMETHODIMP SetNameOf(HWND, PCUITEMID_CHILD, LPCWSTR, SHGDNF, PITEMID_CHILD*) { return E_NOTIMPL; }
};

class Factory : public IClassFactory {
public:
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (riid == IID_IUnknown || riid == IID_IClassFactory) {
            *ppv = static_cast<IClassFactory*>(this);
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    IFACEMETHODIMP_(ULONG) AddRef() { return 2; }
    IFACEMETHODIMP_(ULONG) Release() { return 1; }
    IFACEMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) {
        *ppv = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        WebView2Folder* f = new (std::nothrow) WebView2Folder();
        if (!f) return E_OUTOFMEMORY;
        HRESULT hr = f->QueryInterface(riid, ppv);
        f->Release();
        return hr;
    }
    IFACEMETHODIMP LockServer(BOOL lock) {
        if (lock) InterlockedIncrement(&g_objects); else InterlockedDecrement(&g_objects);
        return S_OK;
    }
} g_factory;

STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, LPVOID* ppv) {
    *ppv = nullptr;
    if (clsid != CLSID_WebView2Folder) return CLASS_E_CLASSNOTAVAILABLE;
    return g_factory.QueryInterface(riid, ppv);
}
STDAPI DllCanUnloadNow() { return g_objects ? S_FALSE : S_OK; }

static LSTATUS SetValue(PCWSTR key, PCWSTR name, DWORD type, const void* data, DWORD size) {
    return RegSetKeyValueW(HKEY_LOCAL_MACHINE, key, name, type, data, size);
}
static LSTATUS SetString(PCWSTR key, PCWSTR name, PCWSTR value) {
    return SetValue(key, name, REG_SZ, value, (DWORD)((lstrlenW(value) + 1) * sizeof(WCHAR)));
}

STDAPI DllRegisterServer() {
    WCHAR path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_inst, path, MAX_PATH);
    if (!n || n == MAX_PATH) return E_FAIL;
    DWORD attrs = SFGAO_FOLDER;
    LSTATUS s = SetString(CLSID_KEY, nullptr, L"WebView2 Folder");
    if (!s) s = SetString(CLSID_KEY L"\\InprocServer32", nullptr, path);
    if (!s) s = SetString(CLSID_KEY L"\\InprocServer32", L"ThreadingModel", L"Apartment");
    if (!s) s = SetValue(CLSID_KEY L"\\ShellFolder", L"Attributes", REG_DWORD, &attrs, sizeof(attrs));
    return HRESULT_FROM_WIN32(s);
}
STDAPI DllUnregisterServer() {
    LSTATUS s = RegDeleteTreeW(HKEY_LOCAL_MACHINE, CLSID_KEY);
    return s == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(s);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_inst = inst; DisableThreadLibraryCalls(inst); }
    else if (reason == DLL_PROCESS_DETACH) UnregisterClassW(WNDCLASS_NAME, inst);
    return TRUE;
}
