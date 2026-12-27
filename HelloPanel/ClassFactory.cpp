#include <shlwapi.h>

#include "ClassFactory.h"
#include "ElementProvider.h"
#include "Guid.h"

extern HINSTANCE g_hInst;
void DllAddRef();
void DllRelease();

CClassFactory::CClassFactory(REFCLSID rclsid) : m_rclsid(rclsid), m_cRef(1)
{
	DllAddRef();
}

CClassFactory::~CClassFactory()
{
	DllRelease();
}

HRESULT CClassFactory::QueryInterface(REFIID riid, void** ppv)
{
	static const QITAB qit[] = {
		QITABENT(CClassFactory, IClassFactory),
		{ 0 },
	};
	return QISearch(this, qit, riid, ppv);
}

ULONG CClassFactory::AddRef()
{
	return (ULONG)InterlockedIncrement(&m_cRef);
}

ULONG CClassFactory::Release()
{
	ULONG cRef = (ULONG)InterlockedDecrement(&m_cRef);
	if (cRef == 0)
	{
		delete this;
	}
	return cRef;
}

HRESULT CClassFactory::CreateInstance(IUnknown* punkOuter, REFIID riid, void** ppv)
{
	*ppv = nullptr;
	if (punkOuter)
	{
		return CLASS_E_NOAGGREGATION;
	}
	if (m_rclsid != CLSID_HelloPanelProvider)
	{
		return CLASS_E_CLASSNOTAVAILABLE;
	}

	CElementProvider* provider = new CElementProvider();
	if (!provider)
	{
		return E_OUTOFMEMORY;
	}

	HRESULT hr = provider->QueryInterface(riid, ppv);
	provider->Release();
	return hr;
}

HRESULT CClassFactory::LockServer(BOOL fLock)
{
	if (fLock)
	{
		DllAddRef();
	}
	else
	{
		DllRelease();
	}
	return S_OK;
}
