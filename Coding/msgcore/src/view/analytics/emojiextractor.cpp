#include "view/analytics/emojiextractor.h"

#include <QVector>

#include <algorithm>

#include "emoji/emoji_text.h"

JEmojiExtractor::JEmojiExtractor(std::size_t maxKeys)
	: m_maxKeys(maxKeys == 0 ? 20000 : maxKeys)
{
}

void JEmojiExtractor::feed(const QString &text)
{
	if (!text.contains(QLatin1Char('[')))
		return;
	const QList<JEmojiSegment> segments = JEmojiText::split(text);
	for (const JEmojiSegment &segment : segments)
	{
		if (!segment.isEmoji())
			continue;
		const auto existing = m_counts.find(segment.id);
		if (existing != m_counts.end())
		{
			++existing.value().count;
			continue;
		}
		if (m_counts.size() >= static_cast<int>(m_maxKeys))
		{
			m_truncated = true;
			continue;
		}
		JViewAnalyticsEmoji item;
		item.label = segment.text;
		item.count = 1;
		item.emojiId = segment.id;
		item.emojiAsset = segment.asset;
		m_counts.insert(segment.id, item);
	}
}

QList<JViewAnalyticsEmoji> JEmojiExtractor::top(std::uint32_t limit) const
{
	QList<JViewAnalyticsEmoji> result;
	if (limit == 0 || m_counts.isEmpty())
		return result;
	QVector<JViewAnalyticsEmoji> entries;
	entries.reserve(m_counts.size());
	for (auto iterator = m_counts.constBegin(); iterator != m_counts.constEnd(); ++iterator)
		entries.append(iterator.value());
	const auto ordered = [](const JViewAnalyticsEmoji &left, const JViewAnalyticsEmoji &right) {
		if (left.count != right.count)
			return left.count > right.count;
		if (left.label.size() != right.label.size())
			return left.label.size() > right.label.size();
		if (left.label != right.label)
			return left.label < right.label;
		return left.emojiId < right.emojiId;
	};
	std::partial_sort(entries.begin(),
		entries.begin() + std::min<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(limit), entries.size()), entries.end(), ordered);
	const int count = std::min<int>(static_cast<int>(limit), entries.size());
	result.reserve(count);
	for (int index = 0; index < count; ++index)
		result.append(entries.at(index));
	return result;
}

bool JEmojiExtractor::truncated() const
{
	return m_truncated;
}
