#pragma once

#include <windows.h>
#include <objbase.h>

class CClassFactory : public IClassFactory
{
public:
	explicit CClassFactory(REFCLSID rclsid);

	IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
	IFACEMETHODIMP_(ULONG) AddRef() override;
	IFACEMETHODIMP_(ULONG) Release() override;

	IFACEMETHODIMP CreateInstance(IUnknown* punkOuter, REFIID riid, void** ppv) override;
	IFACEMETHODIMP LockServer(BOOL fLock) override;

private:
	~CClassFactory();

	REFCLSID m_rclsid;
	LONG m_cRef;
};
