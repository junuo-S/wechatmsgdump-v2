#include "view/analytics/analyticscollector.h"

#include <QMap>
#include <QTime>
#include <QVector>

#include <algorithm>

#include "view/common/messageclassifier.h"

static constexpr std::uint32_t gs_defaultKeywordLimit = 20;
static constexpr std::uint32_t gs_defaultEmojiLimit = 20;
static constexpr std::uint32_t gs_defaultTopConversationLimit = 10;
static constexpr std::size_t gs_keywordTableCapacity = 50000;
static constexpr std::size_t gs_emojiTableCapacity = 4096;

JAnalyticsCollector::JAnalyticsCollector(const JViewAnalyticsRequest &request)
	: m_request(request)
	, m_keywords(gs_keywordTableCapacity)
	, m_emojis(gs_emojiTableCapacity)
{
}

void JAnalyticsCollector::beginConversation(const QString &talker, const QString &displayName)
{
	endConversation();
	m_currentTalker = talker;
	m_inConversation = true;
	m_current = JConversationAccumulator();
	m_current.displayName = displayName;
}

void JAnalyticsCollector::endConversation()
{
	if (!m_inConversation)
		return;
	m_inConversation = false;
	if (m_current.count <= 0)
		return;
	m_conversations.insert(m_currentTalker, m_current);
}

void JAnalyticsCollector::addDay(const QString &day, std::int64_t count, std::int64_t sent)
{
	if (day.isEmpty() || count <= 0)
		return;
	QPair<std::int64_t, std::int64_t> &bucket = m_days[day];
	bucket.first += count;
	bucket.second += sent;
	if (m_inConversation)
	{
		m_current.count += count;
		m_current.sent += sent;
		++m_current.activeDays;
		if (m_current.firstDay.isEmpty() || day < m_current.firstDay)
			m_current.firstDay = day;
		if (m_current.lastDay.isEmpty() || day > m_current.lastDay)
			m_current.lastDay = day;
	}
}

void JAnalyticsCollector::addHour(std::uint32_t hour, std::int64_t count, std::int64_t sent)
{
	if (hour >= m_hours.size() || count <= 0)
		return;
	m_hours[hour].first += count;
	m_hours[hour].second += sent;
}

void JAnalyticsCollector::addType(std::uint32_t rawType, std::uint32_t subType, std::int64_t count)
{
	if (count <= 0)
		return;
	const quint64 packedType = static_cast<quint64>(rawType) | (static_cast<quint64>(subType) << 32);
	m_types[packedType] += count;
}

JKeywordExtractor &JAnalyticsCollector::keywords()
{
	return m_keywords;
}

JEmojiExtractor &JAnalyticsCollector::emojis()
{
	return m_emojis;
}

static std::int64_t DayStartEpoch(const QString &day)
{
	const QDate date = QDate::fromString(day, Qt::ISODate);
	if (!date.isValid())
		return 0;
	return date.startOfDay().toSecsSinceEpoch();
}

void JAnalyticsCollector::finish(JViewAnalyticsReport *report)
{
	if (report == nullptr)
		return;
	endConversation();
	JViewAnalyticsReport result;
	result.conversationScope = m_request.conversationScope;
	result.talker = m_request.talker;
	result.fromTime = m_request.fromTime;
	result.toTime = m_request.toTime;
	QMap<QString, QPair<std::int64_t, std::int64_t>> orderedDays;
	for (auto iterator = m_days.constBegin(); iterator != m_days.constEnd(); ++iterator)
		orderedDays.insert(iterator.key(), iterator.value());
	for (auto iterator = orderedDays.constBegin(); iterator != orderedDays.constEnd(); ++iterator)
	{
		JViewAnalyticsDayCount bucket;
		bucket.day = iterator.key();
		bucket.count = iterator.value().first;
		bucket.sent = iterator.value().second;
		result.days.append(bucket);
		result.total += bucket.count;
		result.sent += bucket.sent;
		result.maxDayCount = std::max(result.maxDayCount, bucket.count);
	}
	result.received = result.total - result.sent;
	result.activeDays = result.days.size();
	if (!result.days.isEmpty())
	{
		result.firstTime = DayStartEpoch(result.days.first().day);
		result.lastTime = DayStartEpoch(result.days.last().day);
	}
	std::uint32_t streak = 0;
	std::uint32_t longestStreak = 0;
	std::uint32_t longestGap = 0;
	QDate previous;
	for (const JViewAnalyticsDayCount &bucket : result.days)
	{
		const QDate date = QDate::fromString(bucket.day, Qt::ISODate);
		if (!date.isValid())
			continue;
		if (previous.isValid())
		{
			const qint64 gap = previous.daysTo(date);
			if (gap == 1)
			{
				++streak;
			}
			else
			{
				streak = 1;
				if (gap > 1)
					longestGap = std::max<std::uint32_t>(longestGap, static_cast<std::uint32_t>(gap - 1));
			}
		}
		else
		{
			streak = 1;
		}
		longestStreak = std::max(longestStreak, streak);
		previous = date;
	}
	result.longestStreakDays = longestStreak;
	result.longestGapDays = longestGap;
	std::uint32_t peakHour = 0;
	std::int64_t peakCount = -1;
	for (std::uint32_t hour = 0; hour < m_hours.size(); ++hour)
	{
		JViewAnalyticsHourCount bucket;
		bucket.hour = hour;
		bucket.count = m_hours[hour].first;
		bucket.sent = m_hours[hour].second;
		result.hours.append(bucket);
		if (bucket.count > peakCount)
		{
			peakCount = bucket.count;
			peakHour = hour;
		}
	}
	result.peakHour = peakHour;
	QHash<int, std::int64_t> typeTotals;
	for (auto iterator = m_types.constBegin(); iterator != m_types.constEnd(); ++iterator)
	{
		const std::uint32_t rawType = static_cast<std::uint32_t>(iterator.key() & 0xFFFFFFFFu);
		const std::uint32_t subType = static_cast<std::uint32_t>(iterator.key() >> 32);
		typeTotals[static_cast<int>(JMessageClassifier::classify(rawType, subType))] += iterator.value();
	}
	QVector<QPair<int, std::int64_t>> typeRows;
	typeRows.reserve(typeTotals.size());
	for (auto iterator = typeTotals.constBegin(); iterator != typeTotals.constEnd(); ++iterator)
		typeRows.append(qMakePair(iterator.key(), iterator.value()));
	std::sort(typeRows.begin(), typeRows.end(), [](const QPair<int, std::int64_t> &left, const QPair<int, std::int64_t> &right) {
		if (left.second != right.second)
			return left.second > right.second;
		return left.first < right.first;
	});
	for (const QPair<int, std::int64_t> &row : typeRows)
	{
		JViewAnalyticsTypeCount bucket;
		bucket.type = static_cast<JMessageType>(row.first);
		bucket.count = row.second;
		result.types.append(bucket);
		if (bucket.type == JMessageType::Text)
			result.textCount += row.second;
	}
	result.conversations = m_conversations.size();
	if (!m_request.conversationScope)
	{
		QVector<JViewAnalyticsConversation> rows;
		rows.reserve(m_conversations.size());
		for (auto iterator = m_conversations.constBegin(); iterator != m_conversations.constEnd(); ++iterator)
		{
			JViewAnalyticsConversation row;
			row.talker = iterator.key();
			row.displayName = iterator.value().displayName;
			row.count = iterator.value().count;
			row.sent = iterator.value().sent;
			row.firstTime = DayStartEpoch(iterator.value().firstDay);
			row.lastTime = DayStartEpoch(iterator.value().lastDay);
			row.activeDays = iterator.value().activeDays;
			rows.append(row);
		}
		std::sort(rows.begin(), rows.end(), [](const JViewAnalyticsConversation &left, const JViewAnalyticsConversation &right) {
			if (left.count != right.count)
				return left.count > right.count;
			return left.talker < right.talker;
		});
		const std::uint32_t limit = m_request.topConversationLimit == 0 ? gs_defaultTopConversationLimit : m_request.topConversationLimit;
		for (const JViewAnalyticsConversation &row : rows)
		{
			if (result.topConversations.size() >= static_cast<int>(limit))
				break;
			result.topConversations.append(row);
		}
	}
	const std::uint32_t keywordLimit = m_request.keywordLimit == 0 ? gs_defaultKeywordLimit : m_request.keywordLimit;
	result.keywords = m_keywords.top(keywordLimit);
	result.keywordsTruncated = m_keywords.truncated();
	const std::uint32_t emojiLimit = m_request.emojiLimit == 0 ? gs_defaultEmojiLimit : m_request.emojiLimit;
	result.emojis = m_emojis.top(emojiLimit);
	result.emojisTruncated = m_emojis.truncated();
	result.textChars = m_keywords.chars();
	*report = result;
}
