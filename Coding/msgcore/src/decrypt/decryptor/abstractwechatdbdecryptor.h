#pragma once

#include <QSharedPointer>
#include <QThreadPool>

#include "decrypt/decryptor/iwechatdbdecryptor.h"

class AbstractWeChatDBDecryptor : public IWeChatDBDecryptor
{
public:
	void setCallbacks(DatabaseProgressCallback progress, DatabaseErrorCallback error, DatabaseFinishedCallback finished) override;
	bool start(const QString &dataRoot, const QString &outputRoot, std::shared_ptr<IDatabaseKeyProvider> keyProvider) override;
	void cancel() override;

private:
	class DecryptTask;
	struct Context;

	QThreadPool m_threadPool;
	QSharedPointer<Context> m_context;
	DatabaseProgressCallback m_progress;
	DatabaseErrorCallback m_error;
	DatabaseFinishedCallback m_finished;
};
