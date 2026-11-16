#pragma once

#include <windows.h>

#include <QByteArray>
#include <QHash>
#include <QString>

#include "decrypt/hook/capturecompletion.h"
#include "decrypt/hook/hookcapturetypes.h"
#include "decrypt/hook/keymatcher.h"

class JKeyJournalReader;

struct JCaptureMonitorConfig
{
	QString dataPath;
	int idleTimeoutMs = 60000;
	int settleMs = 3000;
	int minMatched = 37;
};

class JCaptureMonitor
{
public:
	JCaptureMonitor(const JCaptureMonitorConfig &config, const JHookCaptureCallbacks &callbacks);
	bool run(JKeyJournalReader &journal, HANDLE process, JHookCaptureError &failure);
	bool hasDataPath() const;
	QString dataPath() const;
	int matchedCount() const;
	int databaseCount() const;
	QHash<QString, QByteArray> takeKeys();

private:
	JCaptureMonitorConfig m_config;
	JHookCaptureCallbacks m_callbacks;
	JDatabaseKeyMatcher m_matcher;
	JCaptureCompletionPolicy m_completion;
};
