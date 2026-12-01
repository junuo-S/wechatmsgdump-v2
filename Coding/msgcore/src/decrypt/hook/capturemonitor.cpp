#include "decrypt/hook/capturemonitor.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QUuid>
#include <QtGlobal>

#include <cstdint>
#include <optional>

#include "decrypt/environment/wechatenvironmentlocator.h"
#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.capture");

static constexpr DWORD gs_pollIntervalMs = 200;
static constexpr qint64 gs_discoveryIntervalMs = 2000;
static constexpr qint64 gs_enumerationIntervalMs = 2000;
static constexpr int gs_minimumIdleTimeoutMs = 1000;
static constexpr int gs_maximumSettleMs = 60000;
static constexpr int gs_maximumMinMatched = 10000;

JCaptureSettings JCaptureSettings::load(const QString &path)
{
	JCaptureSettings settings;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
	{
		JUNUOLOG_DEBUG("capture settings file '{}' was not found; using defaults", path.toStdString());
		return settings;
	}
	const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
	const QJsonValue minMatched = root.value(QStringLiteral("minMatched"));
	if (minMatched.isDouble())
		settings.minMatched = qBound(1, minMatched.toInt(settings.minMatched), gs_maximumMinMatched);
	const QJsonValue settleMs = root.value(QStringLiteral("settleMs"));
	if (settleMs.isDouble())
		settings.settleMs = qBound(0, settleMs.toInt(settings.settleMs), gs_maximumSettleMs);
	JUNUOLOG_DEBUG("capture settings: minMatched={}, settleMs={}", settings.minMatched, settings.settleMs);
	return settings;
}

JCaptureSettle::JCaptureSettle(int minMatched, qint64 settleMs)
    : m_settleMs(qBound<qint64>(qint64(0), settleMs, qint64(gs_maximumSettleMs)))
    , m_minMatched(qMax(1, minMatched))
{
}

bool JCaptureSettle::observe(int matched, int databases, qint64 now)
{
	const int minimum = databases > 0 ? qMin(m_minMatched, databases) : m_minMatched;
	if (matched != m_lastMatched || databases != m_lastDatabases)
	{
		m_lastMatched = matched;
		m_lastDatabases = databases;
		if (matched >= minimum)
			m_lastChange = now;
	}
	return m_lastMatched >= minimum && m_lastChange > 0 && now - m_lastChange >= m_settleMs;
}

JCaptureMonitor::JCaptureMonitor(const JCaptureSettings &settings, const QString &dataPath, int idleTimeoutMs)
    : m_settings(settings)
    , m_idleTimeoutMs(idleTimeoutMs)
    , m_settle(settings.minMatched, settings.settleMs)
{
	if (!dataPath.isEmpty())
	{
		m_matcher.setDataPath(dataPath);
		m_matcher.refresh();
	}
	JUNUOLOG_DEBUG("capture monitor created: data='{}', databases={}, idleTimeoutMs={}, minMatched={}, settleMs={}", dataPath.toStdString(),
	               m_matcher.databaseCount(), idleTimeoutMs, settings.minMatched, settings.settleMs);
}

JCaptureMonitor::~JCaptureMonitor()
{
	wipeJournal();
	if (m_journal != nullptr)
	{
		UnmapViewOfFile(m_journal);
		m_journal = nullptr;
	}
	if (m_mapping != nullptr)
	{
		CloseHandle(m_mapping);
		m_mapping = nullptr;
	}
	if (m_event != nullptr)
	{
		CloseHandle(m_event);
		m_event = nullptr;
	}
}

bool JCaptureMonitor::openJournal(SECURITY_ATTRIBUTES *attributes, QString *errorMessage)
{
	const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
	const QString journal = QStringLiteral("Local\\wechatmsgdump_keys_%1").arg(id);
	const QString event = QStringLiteral("Local\\wechatmsgdump_keys_event_%1").arg(id);
	const std::wstring journalName = journal.toStdWString();
	const std::wstring eventName = event.toStdWString();
	const auto size = static_cast<DWORD>(sizeof(hookipc::KeyJournal));
	m_mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, attributes, PAGE_READWRITE, 0, size, journalName.c_str());
	if (m_mapping == nullptr)
	{
		const DWORD error = GetLastError();
		JUNUOLOG_ERROR("failed to create the key journal (win32 error {})", error);
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to create the key journal (%1)").arg(error);
		return false;
	}
	m_journal = static_cast<hookipc::KeyJournal *>(MapViewOfFile(m_mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(hookipc::KeyJournal)));
	if (m_journal == nullptr)
	{
		const DWORD error = GetLastError();
		JUNUOLOG_ERROR("failed to map the key journal (win32 error {})", error);
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to map the key journal (%1)").arg(error);
		return false;
	}
	hookipc::JournalInitialize(m_journal);
	m_event = CreateEventW(attributes, FALSE, FALSE, eventName.c_str());
	if (m_event == nullptr)
	{
		const DWORD error = GetLastError();
		JUNUOLOG_ERROR("failed to create the key event (win32 error {})", error);
		UnmapViewOfFile(m_journal);
		m_journal = nullptr;
		CloseHandle(m_mapping);
		m_mapping = nullptr;
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to create the key event (%1)").arg(error);
		return false;
	}
	ResetEvent(m_event);
	m_journalName = journal.toUtf8().toStdString();
	m_eventName = event.toUtf8().toStdString();
	JUNUOLOG_DEBUG("key journal '{}' and event '{}' are ready", m_journalName, m_eventName);
	return true;
}

const std::string &JCaptureMonitor::journalName() const
{
	return m_journalName;
}

const std::string &JCaptureMonitor::eventName() const
{
	return m_eventName;
}

LONG64 JCaptureMonitor::reserved() const
{
	if (m_journal == nullptr)
		return 0;
	return hookipc::JournalReserved(m_journal);
}

LONG64 JCaptureMonitor::droppedCount() const
{
	if (m_journal == nullptr)
		return 0;
	return hookipc::JournalDropped(m_journal);
}

bool JCaptureMonitor::readKey(LONG64 index, std::uint8_t *key) const
{
	if (m_journal == nullptr)
		return false;
	return hookipc::JournalRead(m_journal, index, key);
}

void JCaptureMonitor::wipeJournal()
{
	if (m_journal != nullptr)
	{
		SecureZeroMemory(m_journal, sizeof(hookipc::KeyJournal));
		hookipc::JournalInitialize(m_journal);
	}
}

bool JCaptureMonitor::run(HANDLE process, const std::function<bool()> &cancelled, const std::function<void(int, int)> &progress, CoreError &errorCode,
                          QString &errorMessage)
{
	qint64 lastActivity = static_cast<qint64>(GetTickCount64());
	qint64 lastDiscovery = 0;
	qint64 lastEnumeration = 0;
	LONG64 readIndex = 0;
	int lastMatched = -1;
	int lastDatabases = -1;
	const DWORD idleTimeout = static_cast<DWORD>(qMax(m_idleTimeoutMs, gs_minimumIdleTimeoutMs));
	JUNUOLOG_INFO("waiting for captured keys: data='{}', databases={}, idleTimeoutMs={}", m_matcher.dataPath().toStdString(), m_matcher.databaseCount(),
	              idleTimeout);
	for (;;)
	{
		if (cancelled && cancelled())
		{
			JUNUOLOG_INFO("the key capture was cancelled");
			errorCode = CoreError::Cancelled;
			errorMessage = QStringLiteral("The key capture was cancelled");
			return false;
		}
		HANDLE handles[2] = {m_event, process};
		const DWORD handleCount = process != nullptr ? 2u : 1u;
		const DWORD wait = WaitForMultipleObjects(handleCount, handles, FALSE, gs_pollIntervalMs);
		if (wait == WAIT_OBJECT_0 + 1)
		{
			JUNUOLOG_WARN("WeChat exited before the key capture finished");
			errorCode = CoreError::ProcessNotFound;
			errorMessage = QStringLiteral("WeChat exited before the key capture finished");
			return false;
		}
		if (wait == WAIT_FAILED)
		{
			JUNUOLOG_ERROR("failed to wait for the key event (win32 error {})", GetLastError());
			errorCode = CoreError::HookUnavailable;
			errorMessage = QStringLiteral("Failed to wait for the hook module");
			return false;
		}
		const qint64 now = static_cast<qint64>(GetTickCount64());
		const LONG64 count = reserved();
		while (readIndex < count && readIndex < static_cast<LONG64>(hookipc::JournalCapacity))
		{
			std::uint8_t key[hookipc::KeySize]{};
			if (!readKey(readIndex, key))
				break;
			++readIndex;
			m_matcher.addKey(key);
		}
		if (!m_matcher.hasDataPath() && now - lastDiscovery >= gs_discoveryIntervalMs)
		{
			lastDiscovery = now;
			const std::optional<WeChatProcessInfo> discovered = JWeChatEnvironmentLocator::locate();
			if (discovered && !discovered->dataPath.isEmpty())
			{
				JUNUOLOG_INFO("discovered the WeChat data path '{}'", discovered->dataPath.toStdString());
				m_matcher.setDataPath(discovered->dataPath);
				m_matcher.refresh();
				lastActivity = now;
			}
		}
		if (m_matcher.hasDataPath() && now - lastEnumeration >= gs_enumerationIntervalMs)
		{
			lastEnumeration = now;
			if (m_matcher.refresh())
				lastActivity = now;
		}
		if (m_matcher.matchedCount() != lastMatched || m_matcher.databaseCount() != lastDatabases)
		{
			lastMatched = m_matcher.matchedCount();
			lastDatabases = m_matcher.databaseCount();
			JUNUOLOG_INFO("key capture progress: matched={}/{}", lastMatched, lastDatabases);
			if (progress)
				progress(lastMatched, lastDatabases);
			if (lastMatched > 0)
				lastActivity = now;
		}
		if (m_settle.observe(m_matcher.matchedCount(), m_matcher.databaseCount(), now))
		{
			JUNUOLOG_INFO("the captured keys have settled: matched={}/{}", m_matcher.matchedCount(), m_matcher.databaseCount());
			return true;
		}
		if (now - lastActivity >= static_cast<qint64>(idleTimeout))
		{
			JUNUOLOG_WARN("the key capture timed out after {} ms with matched={}/{}", idleTimeout, m_matcher.matchedCount(), m_matcher.databaseCount());
			errorCode = CoreError::KeyUnavailable;
			return false;
		}
	}
}

const QString &JCaptureMonitor::dataPath() const
{
	return m_matcher.dataPath();
}

int JCaptureMonitor::matchedCount() const
{
	return m_matcher.matchedCount();
}

int JCaptureMonitor::databaseCount() const
{
	return m_matcher.databaseCount();
}

QHash<QString, QByteArray> JCaptureMonitor::takeKeys()
{
	return m_matcher.takeKeys();
}
