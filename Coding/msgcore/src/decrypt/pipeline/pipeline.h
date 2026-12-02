#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>

#include <QThreadPool>

#include "core_types.h"
#include "decrypt/decryptor/iwechatdbdecryptor.h"
#include "decrypt/pipeline/rungate.h"
#include "decrypt/processreader/iwechatprocessreader.h"

struct JPipelineCallbacks
{
	std::function<void(DecryptStage, int, int, const QString &)> progress;
	std::function<void(CoreError, DecryptStage, const QString &)> error;
	std::function<void(DecryptStage, int, int, const QString &)> finished;
};

class JPipeline
{
public:
	JPipeline();
	JPipeline(const JPipeline &) = delete;
	JPipeline &operator=(const JPipeline &) = delete;
	~JPipeline();

	bool startDecrypt(const WeChatProcessInfo &environment, const DecryptOptions &options, const JPipelineCallbacks &callbacks);
	void cancel();
	void stop();

private:
	void startDecryptV3(std::uint64_t generation, const WeChatProcessInfo &environment, const JPipelineCallbacks &callbacks);
	void startDecryptV4(std::uint64_t generation, const WeChatProcessInfo &environment, const DecryptOptions &options, const JPipelineCallbacks &callbacks);
	bool startDecryptor(std::uint64_t generation, const QString &outputRoot, const QString &dataRoot, std::unique_ptr<IWeChatDBDecryptor> decryptor,
	                    std::shared_ptr<IDatabaseKeyProvider> keyProvider, const JPipelineCallbacks &callbacks);
	void finishDecrypt(const QString &outputRoot, int succeeded, int total, const QStringList &outputs, const JPipelineCallbacks &callbacks);
	void dispatch(const JPipelineCallbacks &callbacks, const QString &label, std::function<void()> work);
	void releaseActivity();

	JRunGate m_gate;
	std::atomic<int> m_active{0};
	std::mutex m_idleMutex;
	std::condition_variable m_idleCv;
	std::mutex m_decryptorMutex;
	std::shared_ptr<IWeChatDBDecryptor> m_decryptor;
	QThreadPool m_dispatcher;
};
