#pragma once

#include <QSharedPointer>
#include <QMutex>
#include <QThreadPool>

#include "decrypt/decryptor/iwechatdbdecryptor.h"

class AbstractWeChatDBDecryptor : public IWeChatDBDecryptor
{
public:
	~AbstractWeChatDBDecryptor() override;

	void setCallbacks(DatabaseProgressCallback progress, DatabaseErrorCallback error, DatabaseFinishedCallback finished) override;
	bool start(const QString &dataRoot, const QString &outputRoot, std::shared_ptr<IDatabaseKeyProvider> keyProvider,
		DatabaseCancelledCallback cancelled = DatabaseCancelledCallback()) override;
	void cancel() override;
	void stop() override;

private:
	class DecryptTask;
	struct Context;

	QThreadPool m_threadPool;
	mutable QMutex m_contextMutex;
	QSharedPointer<Context> m_context;
	DatabaseProgressCallback m_progress;
	DatabaseErrorCallback m_error;
	DatabaseFinishedCallback m_finished;
};
