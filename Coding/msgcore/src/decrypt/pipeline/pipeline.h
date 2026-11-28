#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

#include "core_types.h"
#include "decrypt/decryptor/iwechatdbdecryptor.h"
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
	bool startDecrypt(const WeChatProcessInfo &environment, const DecryptOptions &options, const JPipelineCallbacks &callbacks);
	void cancel();

private:
	void startDecryptV3(const WeChatProcessInfo &environment, const JPipelineCallbacks &callbacks);
	void startDecryptV4(const WeChatProcessInfo &environment, const DecryptOptions &options, const JPipelineCallbacks &callbacks);
	bool startDecryptor(const QString &outputRoot, const QString &dataRoot, std::unique_ptr<IWeChatDBDecryptor> decryptor,
	                    std::shared_ptr<IDatabaseKeyProvider> keyProvider, const JPipelineCallbacks &callbacks);
	void finishDecrypt(const QString &outputRoot, int succeeded, int total, const QStringList &outputs, const JPipelineCallbacks &callbacks);

	std::shared_ptr<IWeChatDBDecryptor> m_decryptor;
	std::mutex m_decryptorMutex;
	std::atomic<bool> m_cancelled{false};
};
