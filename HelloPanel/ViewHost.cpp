#include <shlwapi.h>

#include "ViewHost.h"

extern HINSTANCE g_hInst;

DirectUI::IClassInfo* CHelloViewHost::s_pClassInfo = nullptr;

HRESULT WINAPI CHelloViewHost::Create(DirectUI::Element* pParent, DWORD* pdwDeferCookie, DirectUI::Element** ppElement)
{
	*ppElement = nullptr;

	CHelloViewHost* pHost = DirectUI::HNewAndZero<CHelloViewHost>();
	if (!pHost)
	{
		return E_OUTOFMEMORY;
	}

	HRESULT hr = pHost->Initialize(0, 0, pParent, pdwDeferCookie);
	if (SUCCEEDED(hr))
	{
		*ppElement = pHost;
	}
	else
	{
		pHost->Destroy(false);
	}
	return hr;
}

HRESULT CHelloViewHost::Register()
{
	return DirectUI::ClassInfo<CHelloViewHost, DirectUI::HWNDHost, DirectUI::StandardCreator<CHelloViewHost>>::RegisterGlobal(
		g_hInst, DoGetClassName(), nullptr, 0);
}

DirectUI::IClassInfo* CHelloViewHost::GetClassInfoPtr()
{
	return s_pClassInfo;
}

void WINAPI CHelloViewHost::SetClassInfoPtr(DirectUI::IClassInfo* pClass)
{
	s_pClassInfo = pClass;
}

DirectUI::IClassInfo* CHelloViewHost::GetClassInfoW()
{
	return s_pClassInfo;
}

HWND CHelloViewHost::CreateHWND(HWND hwndParent)
{
	WCHAR path[MAX_PATH];
	DWORD cch = GetModuleFileNameW(g_hInst, path, ARRAYSIZE(path));
	if (cch == 0 || cch >= ARRAYSIZE(path))
	{
		return nullptr;
	}
	PathRemoveFileSpecW(path);
	if (!PathAppendW(path, L"HelloFolder.dll"))
	{
		return nullptr;
	}

	// Keep HelloFolder.dll loaded for the life of this host.
	_hViewDll = LoadLibraryW(path);
	if (!_hViewDll)
	{
		return nullptr;
	}

	typedef HWND (WINAPI *CreateViewFn)(HWND);
	CreateViewFn fn = (CreateViewFn)(void*)GetProcAddress(_hViewDll, "HelloFolderCreateViewWindow");
	if (!fn)
	{
		return nullptr;
	}

	_hwndView = fn(hwndParent);
	return _hwndView;
}

HRESULT CHelloViewHost::AddBehavior(DirectUI::IDuiBehavior* pBehavior)
{
	(void)pBehavior;
	return E_NOTIMPL;
}

HRESULT CHelloViewHost::RemoveBehavior(DirectUI::IDuiBehavior* pBehavior)
{
	(void)pBehavior;
	return E_NOTIMPL;
}

void CHelloViewHost::OnDestroy()
{
	_hwndView = nullptr;
	DirectUI::HWNDHost::OnDestroy();
}
