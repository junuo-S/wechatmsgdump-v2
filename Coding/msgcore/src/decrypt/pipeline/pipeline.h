#pragma once

#include <functional>
#include <memory>
#include <optional>

#include "core_types.h"
#include "decrypt/decryptor/iwechatdbdecryptor.h"
#include "decrypt/processreader/iwechatprocessreader.h"

struct JPipelineCallbacks
{
	std::function<void(DecryptStage, int, int, const QString &)> progress;
	std::function<void(CoreError, DecryptStage, const QString &)> error;
	std::function<void(DecryptStage, const QString &)> finished;
};

class JPipeline
{
public:
	std::optional<WeChatProcessInfo> readEnvironment() const;
	bool startDecrypt(const WeChatProcessInfo &environment, const JPipelineCallbacks &callbacks);
	void cancel();

private:
	void finishDecrypt(const QString &outputRoot, int succeeded, const JPipelineCallbacks &callbacks);

	std::shared_ptr<IWeChatDBDecryptor> m_decryptor;
};
