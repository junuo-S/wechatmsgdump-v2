#include "decrypt/pipeline/pipeline.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRunnable>
#include <QStandardPaths>
#include <QThreadPool>

#include <memory>
#include <mutex>
#include <optional>

#include "decrypt/decryptor/decryptorfactory.h"
#include "decrypt/environment/wechatenvironmentlocator.h"
#include "decrypt/hook/hookcapture.h"
#include "decrypt/merger/wechatdbmerger.h"
#include "decrypt/processreader/processreaderfactory.h"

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
	~JSingleKeyProvider() override
	{
		clear();
	}

private:
	QByteArray m_key;
};

class JMultiKeyProvider final : public IDatabaseKeyProvider
{
public:
	explicit JMultiKeyProvider(QHash<QString, QByteArray> keys)
	    : m_keys(std::move(keys))
	{
	}
	QByteArray keyFor(const QString &relativePath) const override
	{
		return m_keys.value(relativePath);
	}
	void clear() override
	{
		for (auto iterator = m_keys.begin(); iterator != m_keys.end(); ++iterator)
			iterator.value().fill(0);
		m_keys.clear();
	}
	~JMultiKeyProvider() override
	{
		clear();
	}

private:
	QHash<QString, QByteArray> m_keys;
};

static QString OutputRootFor(const QString &wxid)
{
	return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).absoluteFilePath(wxid + QStringLiteral("/decrypted"));
}

static void WipeCaptureKeys(JHookCaptureResult &capture)
{
	for (auto iterator = capture.keys.begin(); iterator != capture.keys.end(); ++iterator)
		iterator.value().fill(0);
	capture.keys.clear();
}

static std::shared_ptr<IDatabaseKeyProvider> BuildKeyProvider(JHookCaptureResult &capture)
{
	QHash<QString, QByteArray> hexKeys;
	for (auto iterator = capture.keys.begin(); iterator != capture.keys.end(); ++iterator)
	{
		hexKeys.insert(iterator.key(), iterator.value().toHex());
		iterator.value().fill(0);
	}
	capture.keys.clear();
	return std::make_shared<JMultiKeyProvider>(std::move(hexKeys));
}

bool JPipeline::startDecrypt(const WeChatProcessInfo &environment, const DecryptOptions &options, const JPipelineCallbacks &callbacks)
{
	const std::uint64_t generation = m_gate.begin();
	if (environment.version == WeChatVersion::V39Version)
	{
		startDecryptV3(generation, environment, callbacks);
		return true;
	}
	if (environment.version == WeChatVersion::V4Version)
	{
		m_active.fetch_add(1);
		QThreadPool::globalInstance()->start(QRunnable::create([this, generation, environment, options, callbacks]()
		{
			try
			{
				startDecryptV4(generation, environment, options, callbacks);
			}
			catch (...)
			{
				if (callbacks.error)
					callbacks.error(CoreError::UnknownError, DecryptStage::DecryptPageStage, QStringLiteral("Unexpected failure while decrypting"));
				if (callbacks.finished)
					callbacks.finished(DecryptStage::DecryptPageStage, 0, 0, QString());
			}
			releaseActivity();
		}));
		return true;
	}
	if (callbacks.error)
		callbacks.error(CoreError::UnsupportedVersion, DecryptStage::LocateStage, QStringLiteral("Unsupported WeChat version"));
	return false;
}

void JPipeline::startDecryptV3(std::uint64_t generation, const WeChatProcessInfo &environment, const JPipelineCallbacks &callbacks)
{
	const std::unique_ptr<IWeChatProcessReader> processReader = JWeChatProcessReaderFactory::createInstance(environment.version);
	std::optional<QByteArray> key = processReader ? processReader->readKey() : std::nullopt;
	if (!key)
	{
		if (callbacks.error)
			callbacks.error(CoreError::KeyUnavailable, DecryptStage::KeyCaptureStage, QStringLiteral("Failed to read the database key"));
		if (callbacks.finished)
			callbacks.finished(DecryptStage::KeyCaptureStage, 0, 0, QString());
		return;
	}
	std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(environment.version);
	if (!decryptor)
	{
		key->fill(0);
		if (callbacks.error)
			callbacks.error(CoreError::UnsupportedVersion, DecryptStage::DecryptPageStage, QStringLiteral("No database decryptor for this version"));
		if (callbacks.finished)
			callbacks.finished(DecryptStage::KeyCaptureStage, 0, 0, QString());
		return;
	}
	QByteArray keyCopy = *key;
	key->fill(0);
	auto provider = std::make_shared<JSingleKeyProvider>(std::move(keyCopy));
	startDecryptor(generation, OutputRootFor(environment.wxid), environment.dataPath, std::move(decryptor), provider, callbacks);
}

void JPipeline::startDecryptV4(std::uint64_t generation, const WeChatProcessInfo &environment, const DecryptOptions &options, const JPipelineCallbacks &callbacks)
{
	if (m_gate.cancelled(generation))
	{
		if (callbacks.finished)
			callbacks.finished(DecryptStage::KeyCaptureStage, 0, 0, QString());
		return;
	}
	if (callbacks.progress)
		callbacks.progress(DecryptStage::KeyCaptureStage, 0, 0, QString());
	JHookCaptureRequest request;
	request.environment = environment;
	request.idleTimeoutMs = static_cast<int>(options.captureTimeoutMs);
	JHookCaptureCallbacks captureCallbacks;
	captureCallbacks.cancelled = [this, generation]() { return m_gate.cancelled(generation); };
	captureCallbacks.progress = [callbacks](int matched, int total)
	{
		if (callbacks.progress)
			callbacks.progress(DecryptStage::KeyCaptureStage, matched, total, QString());
	};
	JHookCaptureError captureError;
	std::optional<JHookCaptureResult> capture = JHookCapture().run(request, captureCallbacks, &captureError);
	if (!capture)
	{
		if (callbacks.error)
			callbacks.error(captureError.code, DecryptStage::KeyCaptureStage, captureError.message);
		if (callbacks.finished)
			callbacks.finished(DecryptStage::KeyCaptureStage, 0, 0, QString());
		return;
	}
	if (!capture->message.isEmpty() && callbacks.error)
		callbacks.error(CoreError::KeyUnavailable, DecryptStage::KeyCaptureStage, capture->message);
	WeChatProcessInfo current = environment;
	const std::optional<WeChatProcessInfo> refreshed = JWeChatEnvironmentLocator::locate();
	if (refreshed && !refreshed->dataPath.isEmpty())
		current = *refreshed;
	if (!capture->dataPath.isEmpty())
		current.dataPath = capture->dataPath;
	if (current.wxid.isEmpty() && !current.dataPath.isEmpty())
		current.wxid = QFileInfo(current.dataPath).fileName();
	std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V4Version);
	if (!decryptor)
	{
		WipeCaptureKeys(*capture);
		if (callbacks.error)
			callbacks.error(CoreError::UnsupportedVersion, DecryptStage::DecryptPageStage, QStringLiteral("No database decryptor for this version"));
		if (callbacks.finished)
			callbacks.finished(DecryptStage::KeyCaptureStage, 0, 0, QString());
		return;
	}
	const QString outputRoot = OutputRootFor(current.wxid);
	auto provider = BuildKeyProvider(*capture);
	startDecryptor(generation, outputRoot, current.dataPath, std::move(decryptor), provider, callbacks);
}

bool JPipeline::startDecryptor(std::uint64_t generation, const QString &outputRoot, const QString &dataRoot, std::unique_ptr<IWeChatDBDecryptor> decryptor,
                               std::shared_ptr<IDatabaseKeyProvider> keyProvider, const JPipelineCallbacks &callbacks)
{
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
	    [this, callbacks, outputRoot](int succeeded, int total, const QStringList &outputs)
	    {
		    finishDecrypt(outputRoot, succeeded, total, outputs, callbacks);
	    });
	bool started = false;
	std::shared_ptr<IWeChatDBDecryptor> target;
	{
		std::lock_guard<std::mutex> lock(m_decryptorMutex);
		if (!m_gate.cancelled(generation))
		{
			m_decryptor = std::move(decryptor);
			target = m_decryptor;
		}
	}
	if (!target)
	{
		if (callbacks.finished)
			callbacks.finished(DecryptStage::CatalogStage, 0, 0, QString());
		return false;
	}
	started = target->start(dataRoot, outputRoot, std::move(keyProvider));
	if (m_gate.cancelled(generation))
		return started;
	if (!started && callbacks.error)
		callbacks.error(CoreError::DataDirNotFound, DecryptStage::CatalogStage, QStringLiteral("No database files found"));
	if (!started && callbacks.finished)
		callbacks.finished(DecryptStage::CatalogStage, 0, 0, QString());
	return started;
}

void JPipeline::cancel()
{
	m_gate.cancel();
	std::shared_ptr<IWeChatDBDecryptor> decryptor;
	{
		std::lock_guard<std::mutex> lock(m_decryptorMutex);
		decryptor = m_decryptor;
	}
	if (decryptor)
		decryptor->cancel();
}

void JPipeline::stop()
{
	m_gate.cancel();
	{
		std::unique_lock<std::mutex> idleLock(m_idleMutex);
		m_idleCv.wait(idleLock, [this] { return m_active.load() == 0; });
	}
	std::shared_ptr<IWeChatDBDecryptor> decryptor;
	{
		std::lock_guard<std::mutex> lock(m_decryptorMutex);
		decryptor.swap(m_decryptor);
	}
	if (decryptor)
	{
		decryptor->cancel();
		decryptor->stop();
	}
}

void JPipeline::releaseActivity()
{
	m_active.fetch_sub(1);
	m_idleCv.notify_all();
}

JPipeline::~JPipeline()
{
	stop();
}

void JPipeline::finishDecrypt(const QString &outputRoot, int succeeded, int total, const QStringList &outputs, const JPipelineCallbacks &callbacks)
{
	if (succeeded == 0 || outputs.isEmpty())
	{
		if (callbacks.error)
			callbacks.error(CoreError::DecryptFailed, DecryptStage::DecryptPageStage, QStringLiteral("No database was decrypted"));
		if (callbacks.finished)
			callbacks.finished(DecryptStage::DecryptPageStage, succeeded, total, outputRoot);
		return;
	}
	const QString mergedPath = QDir(outputRoot).absoluteFilePath(QStringLiteral("merged_db.db"));
	const JMergeReport mergeReport = JWeChatDBMerger::merge(outputs, mergedPath,
	                                                        [callbacks](int done, int mergeTotal)
	                                                        {
		                                                        if (callbacks.progress)
			                                                        callbacks.progress(DecryptStage::MergeStage, done, mergeTotal, QString());
	                                                        });
	const bool merged = mergeReport.created && mergeReport.mergedDatabases > 0;
	if (!merged && callbacks.error)
		callbacks.error(CoreError::DecryptFailed, DecryptStage::MergeStage, QStringLiteral("Failed to merge databases"));
	if (merged && mergeReport.failedTables > 0 && callbacks.error)
		callbacks.error(CoreError::DecryptFailed, DecryptStage::MergeStage, QStringLiteral("%1 tables were not merged").arg(mergeReport.failedTables));
	if (callbacks.finished)
		callbacks.finished(merged ? DecryptStage::MergeStage : DecryptStage::DecryptPageStage, succeeded, total, merged ? mergedPath : outputRoot);
}
