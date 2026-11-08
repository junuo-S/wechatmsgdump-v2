#pragma once

#include <combaseapi.h>
#include <wrl/client.h>

#include "core_events.h"
#include "core_types.h"

using Microsoft::WRL::ComPtr;

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a01")) IJUnknown : public IUnknown{virtual ~IJUnknown(){}};

interface IJCoreObserver;

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a05")) IJCoreSubject : public IJUnknown
{
	virtual void attachObserver(IJCoreObserver * observer) = 0;
	virtual void detachObserver(IJCoreObserver * observer) = 0;
};

interface IJCoreObserver
{
	virtual ~IJCoreObserver()
	{
	}

	virtual bool onCoreEvent(IJCoreEvent * event) = 0;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a04")) IJWeChatDBDecryptManager : public IJCoreSubject
{
	virtual bool startReadWeChatProcess() = 0;
	virtual bool startDecryptDataBase(const DecryptOptions &options) = 0;
	virtual void cancel() = 0;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a03")) IJCoreApplication : public IJUnknown
{
	virtual const char *getVersion() = 0;
	virtual IJWeChatDBDecryptManager *getDecryptManager() = 0;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a02")) IJCoreEntry : public IJUnknown
{
	virtual IJCoreApplication *getCoreApplication() = 0;
};

extern "C" __declspec(dllexport) IJCoreEntry *GetCoreEntry();
