#include "bridge/decrypt_controller.h"

#include <QMetaObject>

#include "core_events.h"
#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("msgui.decrypt");

JDecryptController::JDecryptController(const ComPtr<IJWeChatDBDecryptManager> &manager, const QString &version, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
    , m_version(version)
{
	m_taskHost = new QObject();
	m_taskHost->moveToThread(&m_taskThread);
	m_taskThread.start();
	if (m_manager)
		m_manager->attachObserver(this);
	JUNUOLOG_INFO("core client initialized: version='{}', manager={}", m_version.toStdString(), m_manager != nullptr);
}

JDecryptController::~JDecryptController()
{
	JUNUOLOG_DEBUG("core client is being destroyed");
	if (m_manager)
		m_manager->detachObserver(this);
	m_taskThread.quit();
	m_taskThread.wait();
	delete m_taskHost;
	m_taskHost = nullptr;
}

QString JDecryptController::version() const
{
	return m_version;
}

QString JDecryptController::wxid() const
{
	return m_wxid;
}

QString JDecryptController::versionText() const
{
	return m_versionText;
}

QString JDecryptController::installPath() const
{
	return m_installPath;
}

QString JDecryptController::dataPath() const
{
	return m_dataPath;
}

qulonglong JDecryptController::processId() const
{
	return m_processId;
}

bool JDecryptController::environmentReady() const
{
	return !m_wxid.isEmpty() || !m_versionText.isEmpty();
}

bool JDecryptController::busy() const
{
	return m_busy;
}

double JDecryptController::progress() const
{
	return m_progress;
}

QString JDecryptController::stageText() const
{
	return m_stageText;
}

bool JDecryptController::readWeChatProcess()
{
	if (!m_manager)
	{
		JUNUOLOG_ERROR("environment read requested without a core manager");
		emit failed(tr("Core manager is not available"));
		return false;
	}
	if (m_busy)
	{
		JUNUOLOG_WARN("environment read ignored because a task is already running");
		return false;
	}
	JUNUOLOG_DEBUG("environment read requested");
	m_busy = true;
	emit busyChanged();
	const ComPtr<IJWeChatDBDecryptManager> manager = m_manager;
	QMetaObject::invokeMethod(
	    m_taskHost,
	    [this, manager]()
	    {
		    const bool detected = manager->startReadWeChatProcess();
		    QMetaObject::invokeMethod(this, [this, detected]() { finishEnvironmentRead(detected); }, Qt::QueuedConnection);
	    },
	    Qt::QueuedConnection);
	return true;
}

void JDecryptController::finishEnvironmentRead(bool detected)
{
	m_busy = false;
	emit busyChanged();
	if (!detected)
	{
		JUNUOLOG_WARN("the WeChat environment was not detected");
		emit failed(tr("WeChat 4.x was not found. Start WeChat and stay on the login page."));
	}
	else
		JUNUOLOG_INFO("the WeChat environment was detected");
}

bool JDecryptController::startDecrypt()
{
	if (!m_manager)
	{
		JUNUOLOG_ERROR("decrypt requested without a core manager");
		emit failed(tr("Core manager is not available"));
		return false;
	}
	if (m_busy)
	{
		JUNUOLOG_WARN("decrypt request ignored because a task is already running");
		return false;
	}
	if (!environmentReady())
	{
		JUNUOLOG_WARN("decrypt requested before the WeChat environment was detected");
		emit failed(tr("Please detect the WeChat environment first"));
		return false;
	}
	JUNUOLOG_INFO("decrypt requested: wxid='{}', version='{}', pid={}, data='{}'", m_wxid.toStdString(), m_versionText.toStdString(),
	              static_cast<unsigned long long>(m_processId), m_dataPath.toStdString());
	m_progress = 0.0;
	m_stageText = tr("Starting decryption");
	emit stageChanged();
	m_busy = true;
	emit busyChanged();
	const ComPtr<IJWeChatDBDecryptManager> manager = m_manager;
	QMetaObject::invokeMethod(
	    m_taskHost,
	    [this, manager]()
	    {
		    const bool started = manager->startDecryptDataBase(DecryptOptions{});
		    QMetaObject::invokeMethod(this, [this, started]() { finishStartDecrypt(started); }, Qt::QueuedConnection);
	    },
	    Qt::QueuedConnection);
	return true;
}

void JDecryptController::finishStartDecrypt(bool started)
{
	if (!started)
	{
		JUNUOLOG_WARN("the core rejected the decrypt request");
		m_busy = false;
		emit busyChanged();
	}
	else
		JUNUOLOG_INFO("the core accepted the decrypt request");
}

void JDecryptController::refreshBusyState()
{
	if (!m_busy || !m_manager)
		return;
	if (m_manager->isRunning())
		return;
	JUNUOLOG_WARN("the core is idle but the client was still busy; resetting the busy state");
	m_busy = false;
	emit busyChanged();
}

void JDecryptController::cancelDecrypt()
{
	if (!m_manager)
	{
		JUNUOLOG_WARN("decrypt cancellation ignored because there is no core manager");
		return;
	}
	JUNUOLOG_INFO("decrypt cancellation requested");
	m_manager->cancel();
}

void JDecryptController::applyAccount(const AccountInfo &account)
{
	m_wxid = account.wxid;
	m_versionText = account.versionText;
	m_installPath = account.installPath;
	m_dataPath = account.dataPath;
	m_processId = account.processId;
	JUNUOLOG_INFO("environment: wxid='{}', version='{}', pid={}, install='{}', data='{}'", m_wxid.toStdString(), m_versionText.toStdString(),
	              static_cast<unsigned long long>(m_processId), m_installPath.toStdString(), m_dataPath.toStdString());
	emit environmentChanged();
}

void JDecryptController::applyStage(DecryptStage stage, StageSubType subType, int done, int total, const QString &message)
{
	JUNUOLOG_DEBUG("stage update: stage={}, subType={}, done={}, total={}, message='{}'", static_cast<int>(stage), static_cast<int>(subType), done, total,
	               message.toStdString());
	if (stage == DecryptStage::KeyCaptureStage)
	{
		m_progress = total > 0 ? static_cast<double>(done) / static_cast<double>(total) : 0.0;
		m_stageText = total > 0 ? tr("Capturing database keys %1/%2").arg(done).arg(total) : tr("Waiting for WeChat sign-in");
	}
	else
	{
		m_progress = total > 0 ? static_cast<double>(done) / static_cast<double>(total) : 0.0;
		m_stageText = stage == DecryptStage::MergeStage ? tr("Merging databases %1/%2").arg(done).arg(total)
		                                               : tr("Decrypting databases %1/%2").arg(done).arg(total);
	}
	if (subType == StageSubType::EndSubType)
	{
		m_busy = false;
		m_progress = total > 0 ? static_cast<double>(done) / static_cast<double>(total) : (done > 0 ? 1.0 : 0.0);
		emit busyChanged();
	}
	emit stageChanged();
}

bool JDecryptController::onCoreEvent(IJCoreEvent *event)
{
	if (!event)
		return false;
	switch (event->Type())
	{
	case EventType::StageEvent:
	{
		const auto *stageEvent = static_cast<const JStageEvent *>(event);
		const DecryptStage stage = stageEvent->stage;
		const StageSubType subType = stageEvent->subType;
		const int done = static_cast<int>(stageEvent->done);
		const int total = static_cast<int>(stageEvent->total);
		const QString message = stageEvent->message;
		QMetaObject::invokeMethod(
		    this, [this, stage, subType, done, total, message]() { applyStage(stage, subType, done, total, message); }, Qt::QueuedConnection);
		if (subType == StageSubType::EndSubType && stage == DecryptStage::MergeStage)
		{
			const QString outputPath = message;
			JUNUOLOG_INFO("decrypt finished: output='{}', done={}, total={}", outputPath.toStdString(), done, total);
			QMetaObject::invokeMethod(this, [this, outputPath, done, total]() { emit succeeded(outputPath, done, total); }, Qt::QueuedConnection);
		}
		break;
	}
	case EventType::AccountEvent:
	{
		const auto *accountEvent = static_cast<const JAccountEvent *>(event);
		const AccountInfo account = accountEvent->account;
		QMetaObject::invokeMethod(this, [this, account]() { applyAccount(account); }, Qt::QueuedConnection);
		break;
	}
	case EventType::ErrorEvent:
	{
		const auto *errorEvent = static_cast<const JErrorEvent *>(event);
		const QString message = errorEvent->message;
		JUNUOLOG_ERROR("core error: code={}, stage={}, message='{}'", static_cast<int>(errorEvent->code), static_cast<int>(errorEvent->stage),
		               message.toStdString());
		QMetaObject::invokeMethod(this, [this, message]()
		{
			emit failed(message);
			refreshBusyState();
		}, Qt::QueuedConnection);
		break;
	}
	default:
		break;
	}
	return false;
}
