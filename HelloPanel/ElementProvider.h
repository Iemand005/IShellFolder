#pragma once

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>

#include "DirectUI.h"
#include "undoc.h"

class CElementProvider : public DirectUI::XProvider,
                         public IDUIElementProviderInit,
                         public IFrameNotificationClient,
                         public IFrameShellViewClient,
                         public IObjectWithSite
{
public:
	CElementProvider();
	virtual ~CElementProvider();

	// IUnknown
	IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
	IFACEMETHODIMP_(ULONG) AddRef() override;
	IFACEMETHODIMP_(ULONG) Release() override;

	// DirectUI::XProvider
	STDMETHODIMP CreateDUI(DirectUI::IXElementCP* pcp, HWND* phwnd) override;

	// IDUIElementProviderInit
	HRESULT STDMETHODCALLTYPE SetResourceID(UINT id) override;
	HRESULT STDMETHODCALLTYPE OptionallyTakeInitialFocus(BOOL* result) override;

	// IFrameNotificationClient
	HRESULT STDMETHODCALLTYPE LayoutInitialized() override;
	HRESULT STDMETHODCALLTYPE Notify(WORD* param) override;
	HRESULT STDMETHODCALLTYPE OnNavigateAway() override;
	HRESULT STDMETHODCALLTYPE OnInnerElementDestroyed() override;

	// IFrameShellViewClient
	HRESULT STDMETHODCALLTYPE OnSelectedItemChanged() override;
	HRESULT STDMETHODCALLTYPE OnSelectionChanged() override;
	HRESULT STDMETHODCALLTYPE OnContentsChanged() override;
	HRESULT STDMETHODCALLTYPE OnFolderChanged() override;

	// IObjectWithSite
	HRESULT STDMETHODCALLTYPE SetSite(IUnknown* pUnkSite) override;
	HRESULT STDMETHODCALLTYPE GetSite(REFIID riid, void** ppvSite) override;

private:
	IUnknown* _site;
	bool _processInit;
	bool _threadInit;
};
