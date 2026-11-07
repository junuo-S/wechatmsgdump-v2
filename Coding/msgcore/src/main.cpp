#include "base/com_base.h"
#include "build/version.h"
#include "core_interface.h"
#include "runtime/event_hub.h"

class JWeChatDBDecryptManager : public IJWeChatDBDecryptManager
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJWeChatDBDecryptManager)
	INTERFACE_ENTRY(IJCoreSubject)
	END_INTERFACE_MAP()

	STDMETHODIMP_(bool) StartReadWeChatProcess() override
	{
		return false;
	}

	STDMETHODIMP_(bool) StartDecryptDataBase(const DecryptOptions &) override
	{
		return false;
	}

	STDMETHODIMP_(void) Cancel() override
	{
	}

	STDMETHODIMP_(void) AttachObserver(IJCoreObserver *observer) override
	{
		m_eventHub.attach(observer);
	}

	STDMETHODIMP_(void) DetachObserver(IJCoreObserver *observer) override
	{
		m_eventHub.detach(observer);
	}

private:
	JEventHub m_eventHub;
};

class JCoreApplication : public IJCoreApplication
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJCoreApplication)
	END_INTERFACE_MAP()

	JCoreApplication()
	{
		m_decryptManager.Attach(JUNUO_COM_NEW(JWeChatDBDecryptManager));
	}

	STDMETHODIMP_(const char *) GetVersion() override
	{
		return build::Version();
	}

	STDMETHODIMP_(IJWeChatDBDecryptManager *) GetDecryptManager() override
	{
		return m_decryptManager.Get();
	}

private:
	ComPtr<IJWeChatDBDecryptManager> m_decryptManager;
};

class JCoreEntry : public IJCoreEntry
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJCoreEntry)
	END_INTERFACE_MAP()

	JCoreEntry()
	{
		m_coreApplication.Attach(JUNUO_COM_NEW(JCoreApplication));
	}

	STDMETHODIMP_(IJCoreApplication *) GetCoreApplication() override
	{
		return m_coreApplication.Get();
	}

private:
	ComPtr<IJCoreApplication> m_coreApplication;
};

extern "C" __declspec(dllexport) IJCoreEntry *GetCoreEntry()
{
	static ComPtr<IJCoreEntry> entry = []()
	{
		ComPtr<IJCoreEntry> value;
		value.Attach(JUNUO_COM_NEW(JCoreEntry));
		return value;
	}();
	return entry.Get();
}
