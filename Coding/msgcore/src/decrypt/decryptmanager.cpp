#include "decrypt/decryptmanager.h"

#include "core_events.h"

STDMETHODIMP_(bool) JWeChatDBDecryptManager::startReadWeChatProcess()
{
	const std::optional<WeChatProcessInfo> processInfo = m_pipeline.readEnvironment();
	if (!processInfo)
	{
		JErrorEvent errorEvent;
		errorEvent.code = CoreError::ProcessNotFound;
		errorEvent.stage = DecryptStage::LocateStage;
		errorEvent.message = QStringLiteral("WeChat process not found");
		m_eventHub.notify(&errorEvent);
		return false;
	}
	m_environment = processInfo;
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
	if (!m_running.testAndSetOrdered(0, 1))
	{
		JErrorEvent errorEvent;
		errorEvent.code = CoreError::DecryptFailed;
		errorEvent.stage = DecryptStage::DecryptPageStage;
		errorEvent.message = QStringLiteral("A decryption task is already running");
		m_eventHub.notify(&errorEvent);
		return false;
	}
	if (!m_environment)
	{
		m_running.storeRelaxed(0);
		JErrorEvent errorEvent;
		errorEvent.code = CoreError::ProcessNotFound;
		errorEvent.stage = DecryptStage::LocateStage;
		errorEvent.message = QStringLiteral("WeChat environment is not ready");
		m_eventHub.notify(&errorEvent);
		return false;
	}
	const JPipelineCallbacks callbacks = createCallbacks();
	const bool started = m_pipeline.startDecrypt(*m_environment, callbacks);
	if (!started)
		m_running.storeRelaxed(0);
	return started;
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::cancel()
{
	m_pipeline.cancel();
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::attachObserver(IJCoreObserver *observer)
{
	m_eventHub.attach(observer);
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::detachObserver(IJCoreObserver *observer)
{
	m_eventHub.detach(observer);
}

JPipelineCallbacks JWeChatDBDecryptManager::createCallbacks()
{
	JPipelineCallbacks callbacks;
	callbacks.progress = [this](DecryptStage stage, int done, int total, const QString &message)
	{
		JStageEvent progressEvent;
		progressEvent.stage = stage;
		progressEvent.subType = StageSubType::ProgressSubType;
		progressEvent.done = done;
		progressEvent.total = total;
		progressEvent.message = message;
		m_eventHub.notify(&progressEvent);
	};
	callbacks.error = [this](CoreError code, DecryptStage stage, const QString &message)
	{
		JErrorEvent errorEvent;
		errorEvent.code = code;
		errorEvent.stage = stage;
		errorEvent.message = message;
		m_eventHub.notify(&errorEvent);
	};
	callbacks.finished = [this](DecryptStage stage, const QString &message)
	{
		m_running.storeRelaxed(0);
		JStageEvent endEvent;
		endEvent.stage = stage;
		endEvent.subType = StageSubType::EndSubType;
		endEvent.message = message;
		m_eventHub.notify(&endEvent);
	};
	return callbacks;
}
