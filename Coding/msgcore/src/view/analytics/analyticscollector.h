#pragma once

#include <QDate>
#include <QHash>
#include <QString>

#include <array>
#include <cstdint>

#include "view/analytics/emojiextractor.h"
#include "view/analytics/keywordextractor.h"
#include "core_types.h"

class JAnalyticsCollector
{
public:
	explicit JAnalyticsCollector(const JViewAnalyticsRequest &request);

	void beginConversation(const QString &talker, const QString &displayName);
	void endConversation();

	void addDay(const QString &day, std::int64_t count, std::int64_t sent);
	void addHour(std::uint32_t hour, std::int64_t count, std::int64_t sent);
	void addType(std::uint32_t rawType, std::uint32_t subType, std::int64_t count);

	JKeywordExtractor &keywords();
	JEmojiExtractor &emojis();

	void finish(JViewAnalyticsReport *report);

private:
	struct JConversationAccumulator
	{
		QString displayName;
		std::int64_t count = 0;
		std::int64_t sent = 0;
		QString firstDay;
		QString lastDay;
		std::uint32_t activeDays = 0;
	};

	JViewAnalyticsRequest m_request;
	QHash<QString, JConversationAccumulator> m_conversations;
	QHash<QString, QPair<std::int64_t, std::int64_t>> m_days;
	std::array<QPair<std::int64_t, std::int64_t>, 24> m_hours{};
	QHash<quint64, std::int64_t> m_types;
	JKeywordExtractor m_keywords;
	JEmojiExtractor m_emojis;

	QString m_currentTalker;
	bool m_inConversation = false;
	JConversationAccumulator m_current;
};
