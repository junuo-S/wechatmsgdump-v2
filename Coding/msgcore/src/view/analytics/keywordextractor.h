#pragma once

#include <QHash>
#include <QList>
#include <QString>

#include <cstddef>
#include <cstdint>

#include "core_types.h"

class JKeywordExtractor
{
public:
	explicit JKeywordExtractor(std::size_t maxKeys = 20000);

	void feed(const QString &text);

	QList<JViewAnalyticsKeyword> top(std::uint32_t limit) const;

	std::int64_t chars() const;
	bool truncated() const;

private:
	void addToken(const QString &token, bool cjk);
	void feedPlainText(const QString &text);

	QHash<QString, std::int64_t> m_asciiCounts;
	QHash<QString, std::int64_t> m_cjkCounts2;
	QHash<QString, std::int64_t> m_cjkCounts3;
	QHash<QString, std::int64_t> m_cjkCounts4;
	std::size_t m_maxKeys = 20000;
	std::int64_t m_chars = 0;
	bool m_truncated = false;
};
