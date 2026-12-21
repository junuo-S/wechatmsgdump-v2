#pragma once

#include <QHash>
#include <QList>
#include <QString>

#include <cstddef>
#include <cstdint>

#include "core_types.h"

class JEmojiExtractor
{
public:
	explicit JEmojiExtractor(std::size_t maxKeys = 20000);

	void feed(const QString &text);

	QList<JViewAnalyticsEmoji> top(std::uint32_t limit) const;

	bool truncated() const;

private:
	QHash<QString, JViewAnalyticsEmoji> m_counts;
	std::size_t m_maxKeys = 20000;
	bool m_truncated = false;
};
