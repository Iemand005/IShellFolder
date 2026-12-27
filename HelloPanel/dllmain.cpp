#include <windows.h>
#include <olectl.h>
#include <shlobj.h>
#include <shlwapi.h>

#include "ClassFactory.h"
#include "Guid.h"
#include "resource.h"
#include "../Common.h"

HINSTANCE g_hInst = nullptr;
LONG g_cRefModule = 0;

static const WCHAR c_szLayoutFolderClsid[] = L"{328B0346-7EAF-4BBE-A479-7CB88A095F5B}";

void DllAddRef()
{
	InterlockedIncrement(&g_cRefModule);
}

void DllRelease()
{
	InterlockedDecrement(&g_cRefModule);
}

BOOL APIENTRY DllMain(HINSTANCE hInstance, DWORD dwReason, void* lpReserved)
{
	(void)lpReserved;
	if (dwReason == DLL_PROCESS_ATTACH)
	{
		g_hInst = hInstance;
		DisableThreadLibraryCalls(hInstance);
	}
	return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv)
{
	*ppv = nullptr;
	if (rclsid != CLSID_HelloPanelProvider)
	{
		return CLASS_E_CLASSNOTAVAILABLE;
	}

	CClassFactory* factory = new CClassFactory(rclsid);
	if (!factory)
	{
		return E_OUTOFMEMORY;
	}

	HRESULT hr = factory->QueryInterface(riid, ppv);
	factory->Release();
	return hr;
}

STDAPI DllCanUnloadNow()
{
	return g_cRefModule ? S_FALSE : S_OK;
}

static HRESULT SetStringValue(HKEY hRoot, PCWSTR pszSubKey, PCWSTR pszValueName, PCWSTR pszData, DWORD dwType = REG_SZ)
{
	HKEY hKey = nullptr;
	LSTATUS ls = RegCreateKeyExW(hRoot, pszSubKey, 0, nullptr, REG_OPTION_NON_VOLATILE,
		KEY_WRITE, nullptr, &hKey, nullptr);
	if (ls != ERROR_SUCCESS)
	{
		return HRESULT_FROM_WIN32(ls);
	}

	ls = RegSetValueExW(hKey, pszValueName, 0, dwType,
		reinterpret_cast<const BYTE*>(pszData),
		static_cast<DWORD>((lstrlenW(pszData) + 1) * sizeof(WCHAR)));
	RegCloseKey(hKey);
	return HRESULT_FROM_WIN32(ls);
}

static HRESULT SetDwordValue(HKEY hRoot, PCWSTR pszSubKey, PCWSTR pszValueName, DWORD dwData)
{
	HKEY hKey = nullptr;
	LSTATUS ls = RegCreateKeyExW(hRoot, pszSubKey, 0, nullptr, REG_OPTION_NON_VOLATILE,
		KEY_WRITE, nullptr, &hKey, nullptr);
	if (ls != ERROR_SUCCESS)
	{
		return HRESULT_FROM_WIN32(ls);
	}

	ls = RegSetValueExW(hKey, pszValueName, 0, REG_DWORD,
		reinterpret_cast<const BYTE*>(&dwData), sizeof(dwData));
	RegCloseKey(hKey);
	return HRESULT_FROM_WIN32(ls);
}

static HRESULT WriteApproved()
{
	HKEY hKey = nullptr;
	LSTATUS ls = RegCreateKeyExW(HKEY_LOCAL_MACHINE, APPROVED_KEY, 0, nullptr,
		REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr);
	if (ls != ERROR_SUCCESS)
	{
		return HRESULT_FROM_WIN32(ls);
	}

	ls = RegSetValueExW(hKey, PANEL_CLSID_TEXT, 0, REG_SZ,
		reinterpret_cast<const BYTE*>(L"Hello Folder"),
		static_cast<DWORD>((lstrlenW(L"Hello Folder") + 1) * sizeof(WCHAR)));
	RegCloseKey(hKey);
	return HRESULT_FROM_WIN32(ls);
}

STDAPI DllUnregisterServer();

STDAPI DllRegisterServer()
{
	WCHAR szModulePath[MAX_PATH];
	DWORD cch = GetModuleFileNameW(g_hInst, szModulePath, ARRAYSIZE(szModulePath));
	if (cch == 0 || cch >= ARRAYSIZE(szModulePath))
	{
		return SELFREG_E_CLASS;
	}

	HRESULT hr = S_OK;

	// Control Panel page folder CLSID
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY, nullptr, L"Hello Folder");
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY, L"InfoTip", L"Hello Folder full Explorer page");
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY, L"System.ControlPanel.Category", L"1,5");
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY, L"System.ApplicationName", L"Lasse.HelloFolder");
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY L"\\DefaultIcon", nullptr,
		L"%SystemRoot%\\System32\\imageres.dll,-3", REG_EXPAND_SZ);
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY L"\\InprocServer32", nullptr, szModulePath);
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY L"\\InprocServer32", L"ThreadingModel", L"Apartment");
	if (SUCCEEDED(hr)) hr = SetDwordValue(HKEY_LOCAL_MACHINE, PANEL_KEY L"\\ShellFolder", L"Attributes", 0xA0000000);
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY L"\\Instance", L"CLSID", c_szLayoutFolderClsid);
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_KEY L"\\Instance\\InitPropertyBag", L"ResourceDLL", szModulePath);
	if (SUCCEEDED(hr)) hr = SetDwordValue(HKEY_LOCAL_MACHINE, PANEL_KEY L"\\Instance\\InitPropertyBag", L"ResourceID", IDR_PAGEDEF);

	// Element provider CLSID
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PROVIDER_KEY L"\\InprocServer32", nullptr, szModulePath);
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PROVIDER_KEY L"\\InprocServer32", L"ThreadingModel", L"Apartment");

	// Control Panel namespace and approved shell extension
	if (SUCCEEDED(hr)) hr = SetStringValue(HKEY_LOCAL_MACHINE, PANEL_NAMESPACE_KEY, nullptr, L"Hello Folder");
	if (SUCCEEDED(hr)) hr = WriteApproved();

	if (FAILED(hr))
	{
		DllUnregisterServer();
	}
	return hr;
}

STDAPI DllUnregisterServer()
{
	SHDeleteKeyW(HKEY_LOCAL_MACHINE, PANEL_KEY);
	SHDeleteKeyW(HKEY_LOCAL_MACHINE, PROVIDER_KEY);
	SHDeleteKeyW(HKEY_LOCAL_MACHINE, PANEL_NAMESPACE_KEY);
	RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, APPROVED_KEY, PANEL_CLSID_TEXT);
	return S_OK;
}
