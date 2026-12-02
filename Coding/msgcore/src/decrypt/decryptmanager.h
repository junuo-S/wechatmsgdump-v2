#pragma once

#include <QAtomicInt>

#include "base/com_base.h"
#include "core_interface.h"

#include "decrypt/pipeline/pipeline.h"
#include "decrypt/processreader/iwechatprocessreader.h"
#include "runtime/event_hub.h"

class JWeChatDBDecryptManager : public IJWeChatDBDecryptManager
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJWeChatDBDecryptManager)
	INTERFACE_ENTRY(IJCoreSubject)
	END_INTERFACE_MAP()

	JWeChatDBDecryptManager() = default;
	~JWeChatDBDecryptManager();

	STDMETHODIMP_(bool) startReadWeChatProcess() override;
	STDMETHODIMP_(bool) startDecryptDataBase(const DecryptOptions &options) override;
	STDMETHODIMP_(bool) isRunning() override;
	STDMETHODIMP_(void) cancel() override;
	STDMETHODIMP_(void) attachObserver(IJCoreObserver *observer) override;
	STDMETHODIMP_(void) detachObserver(IJCoreObserver *observer) override;

private:
	JPipelineCallbacks createCallbacks();
	void notifyAccount(const WeChatProcessInfo &environment);
	void notifyError(CoreError code, DecryptStage stage, const QString &message);

	JEventHub m_eventHub;
	QAtomicInt m_running{0};
	JPipeline m_pipeline;
};
