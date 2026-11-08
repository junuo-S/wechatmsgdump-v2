#pragma once

#include <memory>
#include <optional>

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

	STDMETHODIMP_(bool) startReadWeChatProcess() override;
	STDMETHODIMP_(bool) startDecryptDataBase(const DecryptOptions &options) override;
	STDMETHODIMP_(void) cancel() override;
	STDMETHODIMP_(void) attachObserver(IJCoreObserver *observer) override;
	STDMETHODIMP_(void) detachObserver(IJCoreObserver *observer) override;

private:
	JPipelineCallbacks createCallbacks();

	JPipeline m_pipeline;
	JEventHub m_eventHub;
	std::optional<WeChatProcessInfo> m_environment;
	QAtomicInt m_running{0};
};
