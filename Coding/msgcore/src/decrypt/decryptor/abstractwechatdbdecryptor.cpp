#include "decrypt/decryptor/abstractwechatdbdecryptor.h"
#include <QAtomicInt>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRunnable>
struct AbstractWeChatDBDecryptor::Context
{
	QAtomicInt completed;
	QAtomicInt succeeded;
	QAtomicInt cancelled;
	int total = 0;
	QString dataRoot;
	QString outputRoot;
	std::shared_ptr<IDatabaseKeyProvider> keyProvider;
	DatabaseProgressCallback progress;
	DatabaseErrorCallback error;
	DatabaseFinishedCallback finished;
	AbstractWeChatDBDecryptor *owner = nullptr;
};
class AbstractWeChatDBDecryptor::DecryptTask : public QRunnable
{
public:
	DecryptTask(const QSharedPointer<Context> &context, const QString &sourcePath)
	    : m_context(context)
	    , m_sourcePath(sourcePath)
	{
	}
	void run() override
	{
		Context &context = *m_context;
		const QString relativePath = QDir(context.dataRoot).relativeFilePath(m_sourcePath);
		if (context.cancelled.loadRelaxed() == 0)
		{
			const QString outputPath = QDir(context.outputRoot).absoluteFilePath(relativePath);
			QByteArray key = context.keyProvider ? context.keyProvider->keyFor(relativePath) : QByteArray();
			QString reason;
			bool decrypted = false;
			if (key.isEmpty())
				reason = QStringLiteral("missing database key");
			else
				decrypted = context.owner->decryptFile(m_sourcePath, outputPath, key, &reason);
			key.fill(0);
			if (decrypted)
				context.succeeded.ref();
			else if (context.error)
				context.error(relativePath, reason);
		}
		const int done = context.completed.fetchAndAddRelaxed(1) + 1;
		if (context.progress)
			context.progress(done, context.total, relativePath);
		if (done != context.total)
			return;
		if (context.keyProvider)
		{
			context.keyProvider->clear();
			context.keyProvider.reset();
		}
		if (context.finished)
			context.finished(context.succeeded.loadRelaxed(), context.total);
	}

private:
	QSharedPointer<Context> m_context;
	QString m_sourcePath;
};
void AbstractWeChatDBDecryptor::setCallbacks(DatabaseProgressCallback progress, DatabaseErrorCallback error, DatabaseFinishedCallback finished)
{
	m_progress = std::move(progress);
	m_error = std::move(error);
	m_finished = std::move(finished);
}
bool AbstractWeChatDBDecryptor::start(const QString &dataRoot, const QString &outputRoot, std::shared_ptr<IDatabaseKeyProvider> keyProvider)
{
	QStringList databasePaths;
	QDirIterator iterator(dataRoot, QStringList{QStringLiteral("*.db")}, QDir::Files, QDirIterator::Subdirectories);
	while (iterator.hasNext())
		databasePaths.append(iterator.next());
	if (databasePaths.isEmpty())
		return false;
	QSharedPointer<Context> context = QSharedPointer<Context>::create();
	context->total = static_cast<int>(databasePaths.size());
	context->dataRoot = dataRoot;
	context->outputRoot = outputRoot;
	context->keyProvider = std::move(keyProvider);
	context->progress = m_progress;
	context->error = m_error;
	context->finished = m_finished;
	context->owner = this;
	m_context = context;
	m_threadPool.setMaxThreadCount(qMin(4, static_cast<int>(databasePaths.size())));
	for (const QString &databasePath : databasePaths)
		m_threadPool.start(new DecryptTask(context, databasePath));
	return true;
}
void AbstractWeChatDBDecryptor::cancel()
{
	if (m_context)
		m_context->cancelled.storeRelaxed(1);
}
