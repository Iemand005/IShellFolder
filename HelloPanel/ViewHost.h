#pragma once

#include <windows.h>
#include "DirectUI.h"

// DirectUI element that hosts the Win32 view window from HelloFolder.dll.
class CHelloViewHost : public DirectUI::HWNDHost
{
public:
	static HRESULT WINAPI Create(DirectUI::Element* pParent, DWORD* pdwDeferCookie, DirectUI::Element** ppElement);
	static HRESULT Register();
	static DirectUI::IClassInfo* GetClassInfoPtr();
	static void WINAPI SetClassInfoPtr(DirectUI::IClassInfo* pClass);
	static const WCHAR* DoGetClassName() { return L"HelloFolderViewHost"; }

	DirectUI::IClassInfo* GetClassInfoW() override;
	void OnDestroy() override;
	// The submodule headers declare IDuiBehavior inside DirectUI, while the real
	// dui70.dll exports Element::AddBehavior/RemoveBehavior with a global
	// IDuiBehavior. Override both so our vtable does not import the mismatched
	// decorated names. This host never uses behaviors.
	HRESULT AddBehavior(DirectUI::IDuiBehavior* pBehavior) override;
	HRESULT RemoveBehavior(DirectUI::IDuiBehavior* pBehavior) override;

protected:
	HWND CreateHWND(HWND hwndParent) override;

private:
	static DirectUI::IClassInfo* s_pClassInfo;

	HMODULE _hViewDll = nullptr;
	HWND _hwndView = nullptr;
};
