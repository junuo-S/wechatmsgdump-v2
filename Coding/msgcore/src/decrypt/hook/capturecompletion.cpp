#include "decrypt/hook/capturecompletion.h"

JCaptureCompletionPolicy::JCaptureCompletionPolicy(int minMatched, qint64 settleMs)
    : m_minMatched(qMax(1, minMatched))
    , m_settleMs(qBound<qint64>(qint64(0), settleMs, qint64(60000)))
{
}

bool JCaptureCompletionPolicy::observe(int matched, int databases, qint64 now)
{
	if (matched != m_lastMatched || databases != m_lastDatabases)
	{
		m_lastMatched = matched;
		m_lastDatabases = databases;
		if (matched >= m_minMatched)
			m_lastChange = now;
	}
	return m_lastMatched >= m_minMatched && m_lastChange > 0 && now - m_lastChange >= m_settleMs;
}
