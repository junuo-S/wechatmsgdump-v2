#include "decrypt/decryptmanager.h"

#include <optional>

#include "core_events.h"
#include "decrypt/environment/wechatenvironmentlocator.h"

STDMETHODIMP_(bool) JWeChatDBDecryptManager::startReadWeChatProcess()
{
	const std::optional<WeChatProcessInfo> processInfo = JWeChatEnvironmentLocator::locate();
	if (!processInfo)
	{
		JAccountEvent accountEvent;
		m_eventHub.notify(&accountEvent);
		notifyError(CoreError::ProcessNotFound, DecryptStage::LocateStage,
		            QStringLiteral("WeChat is not running. Start WeChat 4.x and stay on the login page."));
		return false;
	}
	notifyAccount(*processInfo);
	return true;
}

STDMETHODIMP_(bool) JWeChatDBDecryptManager::startDecryptDataBase(const DecryptOptions &options)
{
	if (!m_running.testAndSetOrdered(0, 1))
	{
		notifyError(CoreError::DecryptFailed, DecryptStage::DecryptPageStage, QStringLiteral("A decryption task is already running"));
		return false;
	}
	const std::optional<WeChatProcessInfo> processInfo = JWeChatEnvironmentLocator::locate();
	if (!processInfo)
	{
		m_running.storeRelaxed(0);
		notifyError(CoreError::ProcessNotFound, DecryptStage::LocateStage,
		            QStringLiteral("WeChat is not running. Start WeChat 4.x and stay on the login page."));
		return false;
	}
	notifyAccount(*processInfo);
	if (processInfo->version != WeChatVersion::V4Version && processInfo->version != WeChatVersion::V39Version)
	{
		m_running.storeRelaxed(0);
		notifyError(CoreError::UnsupportedVersion, DecryptStage::LocateStage, QStringLiteral("Unsupported WeChat version"));
		return false;
	}
	const bool started = m_pipeline.startDecrypt(*processInfo, options, createCallbacks());
	if (!started)
		m_running.storeRelaxed(0);
	return started;
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::cancel()
{
	m_pipeline.cancel();
}

JWeChatDBDecryptManager::~JWeChatDBDecryptManager()
{
	m_pipeline.stop();
	m_running.storeRelaxed(0);
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::attachObserver(IJCoreObserver *observer)
{
	m_eventHub.attach(observer);
}

STDMETHODIMP_(void) JWeChatDBDecryptManager::detachObserver(IJCoreObserver *observer)
{
	m_eventHub.detach(observer);
}

void JWeChatDBDecryptManager::notifyAccount(const WeChatProcessInfo &environment)
{
	JAccountEvent accountEvent;
	accountEvent.account.wxid = environment.wxid;
	accountEvent.account.exePath = environment.executable;
	accountEvent.account.installPath = environment.installPath;
	accountEvent.account.dataPath = environment.dataPath;
	accountEvent.account.versionText = environment.versionText;
	accountEvent.account.processId = environment.pid;
	accountEvent.account.version = environment.version;
	m_eventHub.notify(&accountEvent);
}

void JWeChatDBDecryptManager::notifyError(CoreError code, DecryptStage stage, const QString &message)
{
	JErrorEvent errorEvent;
	errorEvent.code = code;
	errorEvent.stage = stage;
	errorEvent.message = message;
	m_eventHub.notify(&errorEvent);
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
	callbacks.error = [this](CoreError code, DecryptStage stage, const QString &message) { notifyError(code, stage, message); };
	callbacks.finished = [this](DecryptStage stage, int done, int total, const QString &message)
	{
		m_running.storeRelaxed(0);
		JStageEvent endEvent;
		endEvent.stage = stage;
		endEvent.subType = StageSubType::EndSubType;
		endEvent.done = static_cast<std::uint32_t>(qMax(0, done));
		endEvent.total = static_cast<std::uint32_t>(qMax(0, total));
		endEvent.message = message;
		m_eventHub.notify(&endEvent);
	};
	return callbacks;
}
