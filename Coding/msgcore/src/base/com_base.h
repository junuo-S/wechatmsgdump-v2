#pragma once

#include <atomic>
#include <combaseapi.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

#define BEGIN_INTERFACE_MAP()                                                                                                                                  \
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **object) override                                                                              \
	{                                                                                                                                                          \
		if (!object)                                                                                                                                           \
			return E_POINTER;                                                                                                                                  \
		*object = nullptr;

#define INTERFACE_ENTRY(InterfaceType)                                                                                                                         \
	if (riid == __uuidof(InterfaceType))                                                                                                                       \
	{                                                                                                                                                          \
		*object = static_cast<InterfaceType *>(this);                                                                                                          \
		AddRef();                                                                                                                                              \
		return S_OK;                                                                                                                                           \
	}

#define END_INTERFACE_MAP()                                                                                                                                    \
	if (riid == __uuidof(IUnknown))                                                                                                                            \
	{                                                                                                                                                          \
		*object = static_cast<IUnknown *>(this);                                                                                                               \
		AddRef();                                                                                                                                              \
		return S_OK;                                                                                                                                           \
	}                                                                                                                                                          \
	return E_NOINTERFACE;                                                                                                                                      \
	}

template <typename T> class JunuoComAgent : public T
{
public:
	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return ++m_referenceCount;
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		ULONG referenceCount = --m_referenceCount;
		if (referenceCount == 0)
			delete this;
		return referenceCount;
	}

	static T *Create()
	{
		return new JunuoComAgent;
	}

private:
	std::atomic<ULONG> m_referenceCount{1};
};

#define JUNUO_COM_NEW(TypeName) JunuoComAgent<TypeName>::Create()
