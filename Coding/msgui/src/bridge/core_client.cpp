#include "bridge/core_client.h"

#include <QMetaObject>

#include "core_events.h"

JCoreClient::JCoreClient(QObject *parent)
    : QObject(parent)
{
	IJCoreEntry *entry = GetCoreEntry();
	if (!entry) return;
	m_application = entry->GetCoreApplication();
	if (!m_application) return;
	const char *versionText = m_application->GetVersion();
	m_version = versionText ? QString::fromUtf8(versionText) : QString();
	m_manager = m_application->GetDecryptManager();
	if (m_manager) m_manager->AttachObserver(this);
}

JCoreClient::~JCoreClient()
{
	if (m_manager) m_manager->DetachObserver(this);
}

QString JCoreClient::version() const
{
	return m_version;
}

bool JCoreClient::startReadWeChatProcess()
{
	if (!m_manager)
	{
		emit eventReceived(QStringLiteral("manager is not available"));
		return false;
	}
	const bool started = m_manager->StartReadWeChatProcess();
	emit eventReceived(
	    QStringLiteral("StartReadWeChatProcess -> %1").arg(started ? QStringLiteral("true") : QStringLiteral("false")));
	return started;
}

bool JCoreClient::OnCoreEvent(IJCoreEvent *event)
{
	if (!event) return false;
	QString summary;
	switch (event->Type())
	{
	case EventType::StageEvent:
	{
		const auto *stageEvent = static_cast<const JStageEvent *>(event);
		summary = QStringLiteral("stage=%1 sub=%2 %3/%4")
		              .arg(static_cast<int>(stageEvent->stage))
		              .arg(static_cast<int>(stageEvent->subType))
		              .arg(stageEvent->done)
		              .arg(stageEvent->total);
		break;
	}
	case EventType::AccountEvent:
	{
		const auto *accountEvent = static_cast<const JAccountEvent *>(event);
		summary = QStringLiteral("account wxid=%1 nick=%2 data=%3")
		              .arg(QString::fromStdString(accountEvent->account.wxid))
		              .arg(QString::fromStdString(accountEvent->account.nickName))
		              .arg(QString::fromStdString(accountEvent->account.dataPath));
		break;
	}
	case EventType::ErrorEvent:
	{
		const auto *errorEvent = static_cast<const JErrorEvent *>(event);
		summary = QStringLiteral("error code=%1 stage=%2 message=%3")
		              .arg(static_cast<int>(errorEvent->code))
		              .arg(static_cast<int>(errorEvent->stage))
		              .arg(QString::fromStdString(errorEvent->message));
		break;
	}
	default:
		summary = QStringLiteral("event type=%1").arg(static_cast<int>(event->Type()));
		break;
	}
	QMetaObject::invokeMethod(this, [this, summary]() { emit eventReceived(summary); }, Qt::QueuedConnection);
	return false;
}
