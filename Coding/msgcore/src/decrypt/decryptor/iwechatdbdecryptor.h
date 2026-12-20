#pragma once

#include <functional>
#include <memory>

#include <QByteArray>
#include <QString>
#include <QStringList>

using DatabaseProgressCallback = std::function<void(int done, int total, const QString &relativePath)>;
using DatabaseErrorCallback = std::function<void(const QString &relativePath, const QString &reason)>;
using DatabaseFinishedCallback = std::function<void(int succeeded, int total, const QStringList &outputs)>;
using DatabaseCancelledCallback = std::function<bool()>;

class IDatabaseKeyProvider
{
public:
	virtual ~IDatabaseKeyProvider() = default;

	virtual QByteArray keyFor(const QString &relativePath) const = 0;
	virtual void clear() = 0;
};

class IWeChatDBDecryptor
{
public:
	virtual ~IWeChatDBDecryptor() = default;

	virtual void setCallbacks(DatabaseProgressCallback progress, DatabaseErrorCallback error, DatabaseFinishedCallback finished) = 0;
	virtual bool start(const QString &dataRoot, const QString &outputRoot, std::shared_ptr<IDatabaseKeyProvider> keyProvider,
		DatabaseCancelledCallback cancelled = DatabaseCancelledCallback()) = 0;
	virtual void cancel() = 0;
	virtual void stop() = 0;

	virtual bool decryptFile(const QString &sourcePath, const QString &outputPath, const QByteArray &key, QString *errorMessage = nullptr) const = 0;
};
