#pragma once

#include <combaseapi.h>

#include "core_events.h"
#include "core_types.h"

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a01")) IJUnknown : public IUnknown{virtual ~IJUnknown(){}};

interface IJCoreObserver;

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a05")) IJCoreSubject : public IJUnknown
{
	STDMETHOD_(void, AttachObserver)(IJCoreObserver * observer) PURE;
	STDMETHOD_(void, DetachObserver)(IJCoreObserver * observer) PURE;
};

interface IJCoreObserver
{
	virtual ~IJCoreObserver()
	{
	}

	STDMETHOD_(bool, OnCoreEvent)(IJCoreEvent * event) PURE;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a04")) IJWeChatDBDecryptManager : public IJCoreSubject
{
	STDMETHOD_(bool, StartReadWeChatProcess)() PURE;
	STDMETHOD_(bool, StartDecryptDataBase)(const DecryptOptions &options) PURE;
	STDMETHOD_(void, Cancel)() PURE;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a03")) IJCoreApplication : public IJUnknown
{
	STDMETHOD_(const char *, GetVersion)() PURE;
	STDMETHOD_(IJWeChatDBDecryptManager *, GetDecryptManager)() PURE;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a02")) IJCoreEntry : public IJUnknown
{
	STDMETHOD_(IJCoreApplication *, GetCoreApplication)() PURE;
};

extern "C" __declspec(dllexport) IJCoreEntry *GetCoreEntry();
