#include "decrypt/decryptmanager.h"

#include <optional>

#include "core_events.h"

STDMETHODIMP_(bool) JWeChatDBDecryptManager::startReadWeChatProcess()
{
	const std::optional<WeChatProcessInfo> processInfo = m_pipeline.read();
	if (!processInfo)
	{
		JErrorEvent errorEvent;
		errorEvent.code = CoreError::ProcessNotFound;
		errorEvent.stage = DecryptStage::LocateStage;
		errorEvent.message = QStringLiteral("WeChat process not found");
		m_eventHub.notify(&errorEvent);
		return false;
	}
	JAccountEvent accountEvent;
	accountEvent.account.wxid = processInfo->wxid;
	accountEvent.account.exePath = processInfo->executable;
	accountEvent.account.installPath = processInfo->installPath;
	accountEvent.account.dataPath = processInfo->dataPath;
	accountEvent.account.versionText = processInfo->versionText;
	accountEvent.account.processId = processInfo->pid;
	accountEvent.account.version = processInfo->version;
	m_eventHub.notify(&accountEvent);
	return true;
}

STDMETHODIMP_(bool) JWeChatDBDecryptManager::startDecryptDataBase(const DecryptOptions &)
{
	return false;
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::cancel()
{
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::attachObserver(IJCoreObserver *observer)
{
	m_eventHub.attach(observer);
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::detachObserver(IJCoreObserver *observer)
{
	m_eventHub.detach(observer);
}
