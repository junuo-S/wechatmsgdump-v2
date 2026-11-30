#pragma once

#include <windows.h>

#include <QByteArray>
#include <QHash>
#include <QString>

#include <cstdint>
#include <functional>
#include <string>

#include "core_types.h"
#include "decrypt/hook/keymatcher.h"
#include "hook_protocol.h"

struct JCaptureSettings
{
	int minMatched = 37;
	int settleMs = 3000;
	static JCaptureSettings load(const QString &path = QStringLiteral(":/configs/capture.json"));
};

class JCaptureSettle
{
public:
	JCaptureSettle(int minMatched, qint64 settleMs);
	bool observe(int matched, int databases, qint64 now);

private:
	qint64 m_settleMs;
	int m_minMatched;
	qint64 m_lastChange = 0;
	int m_lastMatched = -1;
	int m_lastDatabases = -1;
};

class JCaptureMonitor
{
public:
	JCaptureMonitor(const JCaptureSettings &settings, const QString &dataPath, int idleTimeoutMs);
	~JCaptureMonitor();
	JCaptureMonitor(const JCaptureMonitor &) = delete;
	JCaptureMonitor &operator=(const JCaptureMonitor &) = delete;
	bool openJournal(SECURITY_ATTRIBUTES *attributes, QString *errorMessage);
	const std::string &journalName() const;
	const std::string &eventName() const;
	bool run(HANDLE process, const std::function<bool()> &cancelled, const std::function<void(int matched, int total)> &progress,
	         CoreError &errorCode, QString &errorMessage);
	const QString &dataPath() const;
	int matchedCount() const;
	int databaseCount() const;
	LONG64 droppedCount() const;
	QHash<QString, QByteArray> takeKeys();

private:
	LONG64 reserved() const;
	bool readKey(LONG64 index, std::uint8_t *key) const;
	void wipeJournal();

	JCaptureSettings m_settings;
	int m_idleTimeoutMs;
	JDatabaseKeyMatcher m_matcher;
	JCaptureSettle m_settle;
	std::string m_journalName;
	std::string m_eventName;
	HANDLE m_mapping = nullptr;
	hookipc::KeyJournal *m_journal = nullptr;
	HANDLE m_event = nullptr;
};
