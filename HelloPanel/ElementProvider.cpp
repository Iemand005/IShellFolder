#include <strsafe.h>

#include "ElementProvider.h"
#include "ViewHost.h"
#include "Guid.h"

extern HINSTANCE g_hInst;
void DllAddRef();
void DllRelease();

CElementProvider::CElementProvider() : _site(nullptr), _processInit(false), _threadInit(false)
{
	HRESULT hr = DirectUI::InitProcessPriv(14, g_hInst, true, true, true);
	if (FAILED(hr))
	{
		WCHAR buffer[96];
		StringCchPrintfW(buffer, ARRAYSIZE(buffer), L"CElementProvider: InitProcessPriv failed: 0x%08X", (unsigned int)hr);
		OutputDebugStringW(buffer);
	}
	else
	{
		_processInit = true;

		hr = CHelloViewHost::Register();
		if (FAILED(hr))
		{
			WCHAR buffer[96];
			StringCchPrintfW(buffer, ARRAYSIZE(buffer), L"CElementProvider: CHelloViewHost::Register failed: 0x%08X", (unsigned int)hr);
			OutputDebugStringW(buffer);
		}
	}

	hr = DirectUI::InitThread(2);
	if (FAILED(hr))
	{
		WCHAR buffer[96];
		StringCchPrintfW(buffer, ARRAYSIZE(buffer), L"CElementProvider: InitThread failed: 0x%08X", (unsigned int)hr);
		OutputDebugStringW(buffer);
	}
	else
	{
		_threadInit = true;
	}

	DllAddRef();
}

CElementProvider::~CElementProvider()
{
	IUnknown_Set(&_site, nullptr);

	if (_threadInit)
	{
		DirectUI::UnInitThread();
	}
	if (_processInit)
	{
		DirectUI::UnInitProcessPriv(g_hInst);
	}

	DllRelease();
}

HRESULT CElementProvider::QueryInterface(REFIID riid, void** ppv)
{
	static const QITAB qit[] = {
		QITABENT(CElementProvider, IDUIElementProviderInit),
		QITABENT(CElementProvider, IFrameNotificationClient),
		QITABENT(CElementProvider, IFrameShellViewClient),
		QITABENT(CElementProvider, IObjectWithSite),
		{ 0 },
	};

	HRESULT hr = QISearch(this, qit, riid, ppv);
	if (FAILED(hr))
	{
		hr = DirectUI::XProvider::QueryInterface(riid, ppv);
	}
	return hr;
}

ULONG CElementProvider::AddRef()
{
	return DirectUI::XProvider::AddRef();
}

ULONG CElementProvider::Release()
{
	ULONG old = _cRef--;
	if (old == 1)
	{
		delete this;
	}
	return old - 1;
}

STDMETHODIMP CElementProvider::CreateDUI(DirectUI::IXElementCP* pcp, HWND* phwnd)
{
	HRESULT hr = DirectUI::XProvider::CreateDUI(pcp, phwnd);
	if (FAILED(hr))
	{
		WCHAR buffer[96];
		StringCchPrintfW(buffer, ARRAYSIZE(buffer), L"CElementProvider::CreateDUI failed: 0x%08X", (unsigned int)hr);
		OutputDebugStringW(buffer);
	}
	return hr;
}

#pragma warning(push)
#pragma warning(disable : 4312)
HRESULT STDMETHODCALLTYPE CElementProvider::SetResourceID(UINT id)
{
	DirectUI::XResourceProvider* prov = nullptr;
	HRESULT hr = DirectUI::XResourceProvider::Create(g_hInst, MAKEINTRESOURCEW(id), L"main", nullptr, &prov);
	if (SUCCEEDED(hr))
	{
		hr = DirectUI::XProvider::Initialize(nullptr, prov);
	}
	return hr;
}
#pragma warning(pop)

HRESULT STDMETHODCALLTYPE CElementProvider::OptionallyTakeInitialFocus(BOOL* result)
{
	*result = FALSE;
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::LayoutInitialized()
{
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::Notify(WORD* param)
{
	(void)param;
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::OnNavigateAway()
{
	SetHandleEnterKey(false);
	_pprovCP = nullptr;
	_peRoot = nullptr;
	_pe = nullptr;
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::OnInnerElementDestroyed()
{
	_pprovCP = nullptr;
	_peRoot = nullptr;
	_pe = nullptr;
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::OnSelectedItemChanged()
{
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::OnSelectionChanged()
{
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::OnContentsChanged()
{
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::OnFolderChanged()
{
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::SetSite(IUnknown* pUnkSite)
{
	IUnknown_Set(&_site, pUnkSite);
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CElementProvider::GetSite(REFIID riid, void** ppvSite)
{
	if (!_site)
	{
		return E_FAIL;
	}
	return _site->QueryInterface(riid, ppvSite);
}
