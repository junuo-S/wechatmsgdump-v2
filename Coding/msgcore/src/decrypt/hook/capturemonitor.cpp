#include "decrypt/hook/capturemonitor.h"

#include <QtGlobal>

#include <cstdint>
#include <optional>

#include "decrypt/environment/wechatenvironmentlocator.h"
#include "decrypt/hook/keyjournalreader.h"
#include "hook_ipc.h"

static constexpr DWORD gs_pollIntervalMs = 200;
static constexpr qint64 gs_discoveryIntervalMs = 2000;
static constexpr qint64 gs_enumerationIntervalMs = 2000;
static constexpr int gs_minimumIdleTimeoutMs = 1000;

JCaptureMonitor::JCaptureMonitor(const JCaptureMonitorConfig &config, const JHookCaptureCallbacks &callbacks)
    : m_config(config)
    , m_callbacks(callbacks)
    , m_completion(config.minMatched, config.settleMs)
{
	if (!m_config.dataPath.isEmpty())
	{
		m_matcher.setDataPath(m_config.dataPath);
		m_matcher.refresh();
	}
}

bool JCaptureMonitor::run(JKeyJournalReader &journal, HANDLE process, JHookCaptureError &failure)
{
	qint64 lastActivity = static_cast<qint64>(GetTickCount64());
	qint64 lastDiscovery = 0;
	qint64 lastEnumeration = 0;
	LONG64 readIndex = 0;
	int lastMatched = -1;
	int lastDatabases = -1;
	const DWORD idleTimeout = static_cast<DWORD>(qMax(m_config.idleTimeoutMs, gs_minimumIdleTimeoutMs));
	for (;;)
	{
		if (m_callbacks.cancelled && m_callbacks.cancelled())
		{
			failure.code = CoreError::Cancelled;
			failure.message = QStringLiteral("The key capture was cancelled");
			return false;
		}
		HANDLE handles[2] = {journal.dataEvent(), process};
		const DWORD handleCount = process != nullptr ? 2u : 1u;
		const DWORD wait = WaitForMultipleObjects(handleCount, handles, FALSE, gs_pollIntervalMs);
		if (wait == WAIT_OBJECT_0 + 1)
		{
			failure.code = CoreError::ProcessNotFound;
			failure.message = QStringLiteral("WeChat exited before the key capture finished");
			return false;
		}
		if (wait == WAIT_FAILED)
		{
			failure.code = CoreError::HookUnavailable;
			failure.message = QStringLiteral("Failed to wait for the hook module");
			return false;
		}
		const qint64 now = static_cast<qint64>(GetTickCount64());
		const LONG64 reserved = journal.reserved();
		while (readIndex < reserved && readIndex < static_cast<LONG64>(hookipc::JournalCapacity))
		{
			std::uint8_t key[hookipc::KeySize]{};
			if (!journal.read(readIndex, key))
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
			if (m_callbacks.progress)
				m_callbacks.progress(lastMatched, lastDatabases);
			if (lastMatched > 0)
				lastActivity = now;
		}
		if (m_completion.observe(m_matcher.matchedCount(), m_matcher.databaseCount(), now))
			return true;
		if (now - lastActivity >= static_cast<qint64>(idleTimeout))
			return false;
	}
}

bool JCaptureMonitor::hasDataPath() const
{
	return m_matcher.hasDataPath();
}

QString JCaptureMonitor::dataPath() const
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
