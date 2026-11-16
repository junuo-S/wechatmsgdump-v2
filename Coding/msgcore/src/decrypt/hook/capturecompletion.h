#pragma once

#include <QtGlobal>

class JCaptureCompletionPolicy
{
public:
	JCaptureCompletionPolicy(int minMatched, qint64 settleMs);
	bool observe(int matched, int databases, qint64 now);

private:
	int m_minMatched;
	qint64 m_settleMs;
	qint64 m_lastChange = 0;
	int m_lastMatched = -1;
	int m_lastDatabases = -1;
};
