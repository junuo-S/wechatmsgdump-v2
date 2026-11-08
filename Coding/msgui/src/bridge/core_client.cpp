#include "bridge/core_client.h"

#include <QMetaObject>

#include "core_events.h"

JCoreClient::JCoreClient(QObject *parent)
    : QObject(parent)
{
	ComPtr<IJCoreEntry> entry(GetCoreEntry());
	if (!entry)
		return;
	m_application = entry->getCoreApplication();
	if (!m_application)
		return;
	const char *versionText = m_application->getVersion();
	m_version = versionText ? QString::fromUtf8(versionText) : QString();
	m_manager = m_application->getDecryptManager();
	if (m_manager)
		m_manager->attachObserver(this);
}

JCoreClient::~JCoreClient()
{
	if (m_manager)
		m_manager->detachObserver(this);
}

QString JCoreClient::version() const
{
	return m_version;
}

QString JCoreClient::wxid() const
{
	return m_wxid;
}

QString JCoreClient::versionText() const
{
	return m_versionText;
}

QString JCoreClient::installPath() const
{
	return m_installPath;
}

QString JCoreClient::dataPath() const
{
	return m_dataPath;
}

qulonglong JCoreClient::processId() const
{
	return m_processId;
}

bool JCoreClient::environmentReady() const
{
	return !m_wxid.isEmpty() || !m_versionText.isEmpty();
}

bool JCoreClient::busy() const
{
	return m_busy;
}

double JCoreClient::progress() const
{
	return m_progress;
}

QString JCoreClient::stageText() const
{
	return m_stageText;
}

QString JCoreClient::outputPath() const
{
	return m_outputPath;
}

bool JCoreClient::readWeChatProcess()
{
	if (!m_manager)
	{
		emit eventReceived(tr("Core manager is not available"));
		return false;
	}
	if (m_busy)
		return false;
	m_busy = true;
	emit busyChanged();
	const bool started = m_manager->startReadWeChatProcess();
	m_busy = false;
	emit busyChanged();
	emit eventReceived(started ? tr("WeChat environment detected") : tr("Failed to read WeChat environment"));
	return started;
}

bool JCoreClient::startDecrypt()
{
	if (!m_manager)
	{
		emit eventReceived(tr("Core manager is not available"));
		return false;
	}
	if (!environmentReady())
	{
		emit eventReceived(tr("Please detect the WeChat environment first"));
		return false;
	}
	m_progress = 0.0;
	m_stageText = tr("Starting decryption");
	m_outputPath.clear();
	emit stageChanged();
	m_busy = true;
	emit busyChanged();
	const bool started = m_manager->startDecryptDataBase(DecryptOptions{});
	if (!started)
	{
		m_busy = false;
		emit busyChanged();
	}
	return started;
}

void JCoreClient::cancelDecrypt()
{
	if (!m_manager)
		return;
	m_manager->cancel();
	emit eventReceived(tr("Cancellation requested"));
}

void JCoreClient::applyAccount(const AccountInfo &account)
{
	m_wxid = account.wxid;
	m_versionText = account.versionText;
	m_installPath = account.installPath;
	m_dataPath = account.dataPath;
	m_processId = account.processId;
	emit environmentChanged();
}

void JCoreClient::applyStage(int stage, int subType, int done, int total, const QString &message)
{
	m_progress = total > 0 ? static_cast<double>(done) / static_cast<double>(total) : 0.0;
	if (stage == static_cast<int>(DecryptStage::MergeStage))
		m_stageText = tr("Merging databases");
	else
		m_stageText = tr("Decrypting databases");
	if (subType == static_cast<int>(StageSubType::EndSubType))
	{
		m_busy = false;
		m_progress = 1.0;
		m_outputPath = message;
		emit busyChanged();
	}
	emit stageChanged();
}

bool JCoreClient::onCoreEvent(IJCoreEvent *event)
{
	if (!event)
		return false;
	QString summary;
	switch (event->Type())
	{
	case EventType::StageEvent:
	{
		const auto *stageEvent = static_cast<const JStageEvent *>(event);
		const int stage = static_cast<int>(stageEvent->stage);
		const int subType = static_cast<int>(stageEvent->subType);
		const int done = static_cast<int>(stageEvent->done);
		const int total = static_cast<int>(stageEvent->total);
		const QString message = stageEvent->message;
		QMetaObject::invokeMethod(
		    this, [this, stage, subType, done, total, message]() { applyStage(stage, subType, done, total, message); }, Qt::QueuedConnection);
		if (subType == static_cast<int>(StageSubType::EndSubType) && stage == static_cast<int>(DecryptStage::MergeStage))
		{
			const QString outputPath = message;
			QMetaObject::invokeMethod(this, [this, outputPath]() { emit succeeded(outputPath); }, Qt::QueuedConnection);
		}
		summary = tr("Stage %1, %2/%3").arg(stage).arg(done).arg(total);
		break;
	}
	case EventType::AccountEvent:
	{
		const auto *accountEvent = static_cast<const JAccountEvent *>(event);
		const AccountInfo account = accountEvent->account;
		QMetaObject::invokeMethod(this, [this, account]() { applyAccount(account); }, Qt::QueuedConnection);
		summary = tr("Account %1, version %2").arg(account.wxid).arg(account.versionText);
		break;
	}
	case EventType::ErrorEvent:
	{
		const auto *errorEvent = static_cast<const JErrorEvent *>(event);
		const QString message = errorEvent->message;
		QMetaObject::invokeMethod(this, [this, message]() { emit failed(message); }, Qt::QueuedConnection);
		summary = tr("Error %1: %2").arg(static_cast<int>(errorEvent->code)).arg(errorEvent->message);
		break;
	}
	default:
		summary = tr("Event type %1").arg(static_cast<int>(event->Type()));
		break;
	}
	QMetaObject::invokeMethod(this, [this, summary]() { emit eventReceived(summary); }, Qt::QueuedConnection);
	return false;
}
