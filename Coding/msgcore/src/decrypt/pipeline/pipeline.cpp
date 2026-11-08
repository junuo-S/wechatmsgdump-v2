#include "decrypt/pipeline/pipeline.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QStandardPaths>

#include <memory>

#include "decrypt/decryptor/decryptorfactory.h"
#include "decrypt/merger/wechatdbmerger.h"
#include "decrypt/processreader/processreaderfactory.h"

static const QList<WeChatVersion> &CandidateVersions()
{
	static const QList<WeChatVersion> s_versions = {WeChatVersion::V39Version, WeChatVersion::V41Version, WeChatVersion::V42Version};
	return s_versions;
}

class JSingleKeyProvider final : public IDatabaseKeyProvider
{
public:
	explicit JSingleKeyProvider(QByteArray key)
	    : m_key(std::move(key))
	{
	}

	QByteArray keyFor(const QString &) const override
	{
		return m_key;
	}

	void clear() override
	{
		m_key.fill(0);
		m_key.clear();
	}

private:
	QByteArray m_key;
};

std::optional<WeChatProcessInfo> JPipeline::readEnvironment() const
{
	for (const WeChatVersion version : CandidateVersions())
	{
		const std::unique_ptr<IWeChatProcessReader> processReader = JWeChatProcessReaderFactory::createInstance(version);
		if (!processReader)
			continue;
		std::optional<WeChatProcessInfo> processInfo = processReader->read();
		if (processInfo)
			return processInfo;
	}
	return std::nullopt;
}

bool JPipeline::startDecrypt(const WeChatProcessInfo &environment, const JPipelineCallbacks &callbacks)
{
	if (environment.version != WeChatVersion::V39Version)
	{
		if (callbacks.error)
			callbacks.error(CoreError::UnsupportedVersion, DecryptStage::DecryptPageStage, QStringLiteral("Only WeChat 3.9 is supported now"));
		return false;
	}
	const std::unique_ptr<IWeChatProcessReader> processReader = JWeChatProcessReaderFactory::createInstance(environment.version);
	std::optional<QByteArray> key = processReader ? processReader->readKey() : std::nullopt;
	if (!key)
	{
		if (callbacks.error)
			callbacks.error(CoreError::KeyUnavailable, DecryptStage::KeyCaptureStage, QStringLiteral("Failed to read the database key"));
		return false;
	}
	std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(environment.version);
	if (!decryptor)
	{
		key->fill(0);
		if (callbacks.error)
			callbacks.error(CoreError::UnsupportedVersion, DecryptStage::DecryptPageStage, QStringLiteral("No database decryptor for this version"));
		return false;
	}
	const QString outputRoot =
	    QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).absoluteFilePath(environment.wxid + QStringLiteral("/decrypted"));
	QFile::remove(QDir(outputRoot).absoluteFilePath(QStringLiteral("merged_db.db")));
	decryptor->setCallbacks(
	    [callbacks](int done, int total, const QString &relativePath)
	    {
		    if (callbacks.progress)
			    callbacks.progress(DecryptStage::DecryptPageStage, done, total, relativePath);
	    },
	    [callbacks](const QString &relativePath, const QString &reason)
	    {
		    if (callbacks.error)
			    callbacks.error(CoreError::DecryptFailed, DecryptStage::DecryptPageStage,
			                    reason.isEmpty() ? relativePath : relativePath + QStringLiteral(": ") + reason);
	    },
	    [this, callbacks, outputRoot](int succeeded, int) { finishDecrypt(outputRoot, succeeded, callbacks); });
	QByteArray keyCopy = *key;
	key->fill(0);
	auto keyProvider = std::make_shared<JSingleKeyProvider>(std::move(keyCopy));
	m_decryptor = std::move(decryptor);
	const bool started = m_decryptor->start(environment.dataPath, outputRoot, keyProvider);
	if (!started && callbacks.error)
		callbacks.error(CoreError::DataDirNotFound, DecryptStage::CatalogStage, QStringLiteral("No database files found"));
	return started;
}

void JPipeline::cancel()
{
	if (m_decryptor)
		m_decryptor->cancel();
}

void JPipeline::finishDecrypt(const QString &outputRoot, int succeeded, const JPipelineCallbacks &callbacks)
{
	if (succeeded == 0)
	{
		if (callbacks.finished)
			callbacks.finished(DecryptStage::DecryptPageStage, outputRoot);
		return;
	}
	QStringList decryptedPaths;
	QDirIterator iterator(outputRoot, QStringList{QStringLiteral("*.db")}, QDir::Files, QDirIterator::Subdirectories);
	while (iterator.hasNext())
	{
		const QString path = iterator.next();
		if (QFileInfo(path).fileName().compare(QStringLiteral("merged_db.db"), Qt::CaseInsensitive) != 0)
			decryptedPaths.append(path);
	}
	const QString mergedPath = QDir(outputRoot).absoluteFilePath(QStringLiteral("merged_db.db"));
	JWeChatDBMerger::merge(decryptedPaths, mergedPath,
	                       [callbacks](int done, int mergeTotal)
	                       {
		                       if (callbacks.progress)
			                       callbacks.progress(DecryptStage::MergeStage, done, mergeTotal, QString());
	                       });
	if (callbacks.finished)
		callbacks.finished(DecryptStage::MergeStage, mergedPath);
}
