#include "decrypt/decryptor/abstractwechatdbdecryptor.h"

#include <atomic>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QRunnable>
#include <QSet>

#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.decryptor");

struct AbstractWeChatDBDecryptor::Context
{
	std::atomic<int> completed{0};
	std::atomic<int> succeeded{0};
	std::atomic<bool> cancelled{false};
	int total = 0;
	QString dataRoot;
	QString outputRoot;
	std::shared_ptr<IDatabaseKeyProvider> keyProvider;
	DatabaseProgressCallback progress;
	DatabaseErrorCallback error;
	DatabaseFinishedCallback finished;
	AbstractWeChatDBDecryptor *owner = nullptr;
	QMutex outputsLock;
	QStringList outputs;
};

class AbstractWeChatDBDecryptor::DecryptTask : public QRunnable
{
public:
	DecryptTask(const QSharedPointer<Context> &context, const QString &sourcePath, const QString &outputPath, const QString &relativePath)
	    : m_context(context)
	    , m_sourcePath(sourcePath)
	    , m_outputPath(outputPath)
	    , m_relativePath(relativePath)
	{
	}
	void run() override
	{
		Context &context = *m_context;
		bool decrypted = false;
		QByteArray key;
		QString reason;
		try
		{
			decrypted = decryptDatabase(context, key, reason);
		}
		catch (...)
		{
			decrypted = false;
			reason = QStringLiteral("unexpected failure while decrypting the database");
			JUNUOLOG_ERROR("unexpected failure while decrypting '{}'", m_relativePath.toStdString());
		}
		key.fill(0);
		try
		{
			complete(context, decrypted, reason);
		}
		catch (...)
		{
		}
	}

private:
	bool decryptDatabase(Context &context, QByteArray &key, QString &reason) const
	{
		if (context.cancelled.load())
		{
			JUNUOLOG_DEBUG("skipping '{}' because decryption was cancelled", m_relativePath.toStdString());
			return false;
		}
		key = context.keyProvider ? context.keyProvider->keyFor(m_relativePath) : QByteArray();
		if (key.isEmpty())
		{
			JUNUOLOG_ERROR("no database key was captured for '{}'", m_relativePath.toStdString());
			return false;
		}
		return context.owner->decryptFile(m_sourcePath, m_outputPath, key, &reason);
	}

	void complete(Context &context, bool decrypted, const QString &reason) const
	{
		if (!reason.isEmpty() && context.error)
			context.error(m_relativePath, reason);
		if (decrypted)
		{
			{
				const QMutexLocker locker(&context.outputsLock);
				context.outputs.append(m_outputPath);
			}
			context.succeeded.fetch_add(1);
		}
		const int done = context.completed.fetch_add(1, std::memory_order_acq_rel) + 1;
		if (context.progress)
			context.progress(done, context.total, m_relativePath);
		if (done != context.total)
			return;
		if (context.keyProvider)
		{
			context.keyProvider->clear();
			context.keyProvider.reset();
		}
		if (context.finished)
		{
			QStringList produced;
			{
				const QMutexLocker locker(&context.outputsLock);
				produced = context.outputs;
			}
			context.finished(context.succeeded.load(), context.total, produced);
		}
	}
	QSharedPointer<Context> m_context;
	QString m_sourcePath;
	QString m_outputPath;
	QString m_relativePath;
};

struct PlannedDatabase
{
	QString sourcePath;
	QString outputPath;
	QString relativePath;
};

void AbstractWeChatDBDecryptor::setCallbacks(DatabaseProgressCallback progress, DatabaseErrorCallback error, DatabaseFinishedCallback finished)
{
	m_progress = std::move(progress);
	m_error = std::move(error);
	m_finished = std::move(finished);
}

bool AbstractWeChatDBDecryptor::start(const QString &dataRoot, const QString &outputRoot, std::shared_ptr<IDatabaseKeyProvider> keyProvider)
{
	JUNUOLOG_INFO("scanning '{}' for databases, output '{}'", dataRoot.toStdString(), outputRoot.toStdString());
	QStringList databasePaths;
	QDirIterator iterator(dataRoot, QStringList{QStringLiteral("*.db")}, QDir::Files, QDirIterator::Subdirectories);
	while (iterator.hasNext())
		databasePaths.append(iterator.next());
	if (databasePaths.isEmpty())
	{
		JUNUOLOG_WARN("no .db files were found under '{}'", dataRoot.toStdString());
		return false;
	}
	JUNUOLOG_DEBUG("found {} database files", static_cast<int>(databasePaths.size()));
	databasePaths.sort();
	const QDir dataDirectory(dataRoot);
	QList<PlannedDatabase> plan;
	QSet<QString> preparedDirectories;
	for (const QString &databasePath : databasePaths)
	{
		const QString relativePath = dataDirectory.relativeFilePath(databasePath);
		const QString outputPath = QDir(outputRoot).absoluteFilePath(relativePath);
		if (QDir::isAbsolutePath(relativePath) || QDir::cleanPath(outputPath).compare(QDir::cleanPath(databasePath), Qt::CaseInsensitive) == 0)
		{
			JUNUOLOG_WARN("refusing to overwrite the source database '{}'", relativePath.toStdString());
			if (m_error)
				m_error(relativePath, QStringLiteral("refused to overwrite the source database"));
			continue;
		}
		const QString directory = QFileInfo(outputPath).absolutePath();
		if (!preparedDirectories.contains(directory))
		{
			QDir().mkpath(directory);
			preparedDirectories.insert(directory);
		}
		plan.append(PlannedDatabase{databasePath, outputPath, relativePath});
	}
	if (plan.isEmpty())
	{
		JUNUOLOG_WARN("the decryption plan is empty");
		return false;
	}
	JUNUOLOG_INFO("decrypt plan: {} databases", static_cast<int>(plan.size()));
	QSharedPointer<Context> context = QSharedPointer<Context>::create();
	context->total = static_cast<int>(plan.size());
	context->dataRoot = dataRoot;
	context->outputRoot = outputRoot;
	context->keyProvider = std::move(keyProvider);
	context->progress = m_progress;
	context->error = m_error;
	context->finished = m_finished;
	context->owner = this;
	m_context = context;
	m_threadPool.setMaxThreadCount(qMin(4, context->total));
	for (const PlannedDatabase &database : plan)
		m_threadPool.start(new DecryptTask(context, database.sourcePath, database.outputPath, database.relativePath));
	return true;
}

void AbstractWeChatDBDecryptor::cancel()
{
	JUNUOLOG_INFO("cancelling database decryption");
	if (m_context)
		m_context->cancelled.store(true);
}

void AbstractWeChatDBDecryptor::stop()
{
	JUNUOLOG_DEBUG("stopping database decryption and waiting for worker tasks");
	QSharedPointer<Context> context = m_context;
	m_context.reset();
	if (context)
		context->cancelled.store(true);
	m_threadPool.clear();
	m_threadPool.waitForDone();
	JUNUOLOG_DEBUG("database decryption workers have stopped");
}

AbstractWeChatDBDecryptor::~AbstractWeChatDBDecryptor()
{
	stop();
}
