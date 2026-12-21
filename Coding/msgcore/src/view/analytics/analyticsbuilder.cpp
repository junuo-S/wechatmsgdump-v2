#include "view/analytics/analyticsbuilder.h"

#include <QHash>
#include <QPair>
#include <QRegularExpression>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>

#include "junuolog/junuolog.h"
#include "view/analytics/analyticscollector.h"
#include "view/analytics/analyticsschema.h"
#include "view/codec/payloaddecoder.h"
#include "view/parser/databaseparser.h"

JUNUOLOG_MODULE("core.view");

namespace
{
constexpr int gs_cancelCheckRows = 512;
constexpr int gs_maxKeywordTextLength = 4096;
constexpr int gs_progressLogRows = 20000;
constexpr std::int64_t gs_keywordRowLimit = 300000;

const QRegularExpression &MessageTablePattern()
{
	static const QRegularExpression pattern(QStringLiteral("^Msg_[0-9a-fA-F]{32}$"));
	return pattern;
}

QString QuoteIdentifier(const QString &name)
{
	QString escaped = name;
	escaped.replace(QLatin1Char('"'), QLatin1String("\"\""));
	return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString BuildWhereClause(const JAnalyticsSchema &schema, const JViewAnalyticsRequest &request, bool filterByTalker)
{
	QStringList conditions;
	conditions.append(QStringLiteral("%1 > 0").arg(schema.timeColumn));
	if (request.fromTime > 0)
		conditions.append(QStringLiteral("%1 >= %2").arg(schema.timeColumn, QString::number(request.fromTime)));
	if (request.toTime > 0)
		conditions.append(QStringLiteral("%1 <= %2").arg(schema.timeColumn, QString::number(request.toTime)));
	if (filterByTalker)
		conditions.append(schema.talkerColumn + QStringLiteral(" = ?"));
	return conditions.join(QStringLiteral(" AND "));
}

bool ExecQuery(QSqlQuery &query, const QString &sql, const QString &talker, bool filterByTalker, QString *errorMessage)
{
	if (!query.prepare(sql))
	{
		*errorMessage = query.lastError().text();
		return false;
	}
	if (filterByTalker)
		query.addBindValue(talker);
	if (!query.exec())
	{
		*errorMessage = query.lastError().text();
		return false;
	}
	return true;
}

bool IsCancelled(const JDatabaseParser &databaseParser, const JViewAnalyticsRequest &request)
{
	if (databaseParser.isCancelled())
		return true;
	return request.cancelToken != nullptr && request.cancelToken->load();
}

struct JAnalyticsTarget
{
	QString table;
	QString talker;
	QString displayName;
	bool filterByTalker = false;
};
}

bool JAnalyticsBuilder::build(JDatabaseParser &databaseParser, const JViewAnalyticsRequest &request,
	const QList<JViewConversation> &conversations, JViewAnalyticsReport *report, QString *errorMessage)
{
	if (report == nullptr)
		return false;
	QString localError;
	QString *errorOut = errorMessage != nullptr ? errorMessage : &localError;
	auto failIfCancelled = [&]() {
		if (!IsCancelled(databaseParser, request))
			return false;
		*errorOut = QStringLiteral("操作已取消");
		return true;
	};
	if (failIfCancelled())
		return false;
	const JAnalyticsSchema schema = JAnalyticsSchema::probe(databaseParser.connection(), databaseParser.version(), errorOut);
	if (!schema.valid)
		return false;
	QList<QPair<QString, QString>> wanted;
	if (request.conversationScope)
	{
		if (request.talker.isEmpty())
		{
			*errorOut = QStringLiteral("没有指定要统计的会话");
			return false;
		}
		wanted.append(qMakePair(request.talker, databaseParser.displayName(request.talker, request.talker)));
	}
	else if (!request.talkers.isEmpty())
	{
		for (const QString &talker : request.talkers)
		{
			if (!talker.isEmpty())
				wanted.append(qMakePair(talker, databaseParser.displayName(talker, talker)));
		}
		if (wanted.isEmpty())
		{
			*errorOut = QStringLiteral("没有可统计的会话");
			return false;
		}
	}
	else
	{
		for (const JViewConversation &conversation : conversations)
			wanted.append(qMakePair(conversation.talker, conversation.name.isEmpty() ? conversation.talker : conversation.name));
		if (wanted.isEmpty())
		{
			*errorOut = QStringLiteral("没有可统计的会话");
			return false;
		}
	}
	JViewAnalyticsReport result;
	result.conversationScope = request.conversationScope;
	result.talker = request.talker;
	result.fromTime = request.fromTime;
	result.toTime = request.toTime;
	result.sentAvailable = schema.sentAvailable;
	result.keywordsAvailable = request.includeKeywords && !schema.textColumn.isEmpty();
	result.emojisAvailable = request.includeEmojis && !schema.textColumn.isEmpty();
	QList<JAnalyticsTarget> targets;
	QSet<QString> seenTargets;
	for (const QPair<QString, QString> &item : wanted)
	{
		const JAnalyticsSource source = databaseParser.analyticsSource(item.first);
		if (source.table.isEmpty())
		{
			++result.skippedTables;
			continue;
		}
		JAnalyticsTarget target;
		target.table = source.table;
		target.talker = item.first;
		target.displayName = item.second;
		target.filterByTalker = source.filterByTalker;
		const QString key = target.table + QLatin1Char('\x1f') + target.talker;
		if (seenTargets.contains(key))
			continue;
		seenTargets.insert(key);
		targets.append(target);
	}
	if (targets.isEmpty())
	{
		*errorOut = QStringLiteral("没有可统计的消息数据");
		return false;
	}
	const bool singleTarget = targets.size() == 1;
	const QSqlDatabase database = databaseParser.connection().database();
	const QString selfUserName = databaseParser.selfUserName();
	JAnalyticsCollector collector(request);
	QHash<QString, QString> selfExpressions;
	bool allSelfKnown = true;
	for (const JAnalyticsTarget &target : targets)
	{
		const QString key = target.table + QLatin1Char('\x1f') + target.talker;
		if (selfExpressions.contains(key))
			continue;
		bool selfKnown = false;
		const QString selfExpression = schema.selfExpressionFor(databaseParser.connection(), target.table, target.talker,
			selfUserName, &selfKnown);
		selfExpressions.insert(key, selfExpression);
		if (!selfKnown)
			allSelfKnown = false;
	}
	result.sentAvailable = schema.sentAvailable && allSelfKnown;
	for (const JAnalyticsTarget &target : targets)
	{
		if (failIfCancelled())
			return false;
		if (schema.singleTable)
		{
			if (target.table.compare(QLatin1String("MSG"), Qt::CaseInsensitive) != 0)
			{
				++result.skippedTables;
				continue;
			}
		}
		else if (!MessageTablePattern().match(target.table).hasMatch())
		{
			++result.skippedTables;
			continue;
		}
		++result.scannedTables;
		const QString whereClause = BuildWhereClause(schema, request, target.filterByTalker);
		bool targetFailed = false;

		const QString selfExpression = selfExpressions.value(target.table + QLatin1Char('\x1f') + target.talker, QStringLiteral("0"));
		const QString tableName = QuoteIdentifier(target.table);
		QString queryError;

		const QString daysSql =
			QStringLiteral("SELECT date(%1, 'unixepoch', 'localtime') AS day, COUNT(*), COALESCE(SUM(%2), 0) FROM %3 WHERE %4 GROUP BY day")
				.arg(schema.timeColumn, selfExpression, tableName, whereClause);
		QSqlQuery daysQuery(database);
		if (!ExecQuery(daysQuery, daysSql, target.talker, target.filterByTalker, &queryError))
		{
			JUNUOLOG_WARN("analytics day query failed on {}: {}", target.table.toStdString(), queryError.toStdString());
			if (singleTarget)
			{
				*errorOut = queryError;
				return false;
			}
			++result.failedTables;
			result.partial = true;
			continue;
		}
		if (failIfCancelled())
			return false;
		collector.beginConversation(target.talker, target.displayName);
		while (daysQuery.next())
		{
			if (failIfCancelled())
				return false;
			collector.addDay(daysQuery.value(0).toString(), daysQuery.value(1).toLongLong(), daysQuery.value(2).toLongLong());
		}
		collector.endConversation();

		const QString hoursSql =
			QStringLiteral("SELECT CAST(strftime('%H', %1, 'unixepoch', 'localtime') AS INTEGER) AS hour, COUNT(*), "
			               "COALESCE(SUM(%2), 0) FROM %3 WHERE %4 GROUP BY hour")
				.arg(schema.timeColumn, selfExpression, tableName, whereClause);
		QSqlQuery hoursQuery(database);
		if (ExecQuery(hoursQuery, hoursSql, target.talker, target.filterByTalker, &queryError))
		{
			while (hoursQuery.next())
			{
				if (failIfCancelled())
					return false;
				const auto hour = static_cast<std::uint32_t>(hoursQuery.value(0).toLongLong());
				collector.addHour(hour, hoursQuery.value(1).toLongLong(), hoursQuery.value(2).toLongLong());
			}
		}
		else
		{
			JUNUOLOG_WARN("analytics hour query failed on {}: {}", target.table.toStdString(), queryError.toStdString());
			targetFailed = true;
		}
		if (failIfCancelled())
			return false;

		const QString typesSql = QStringLiteral("SELECT (%1) AS kind, COUNT(*) FROM %2 WHERE %3 GROUP BY kind")
			.arg(schema.typeExpression, tableName, whereClause);
		QSqlQuery typesQuery(database);
		if (ExecQuery(typesQuery, typesSql, target.talker, target.filterByTalker, &queryError))
		{
			while (typesQuery.next())
			{
				if (failIfCancelled())
					return false;
				const quint64 packed = static_cast<quint64>(typesQuery.value(0).toLongLong());
				collector.addType(static_cast<std::uint32_t>(packed & 0xFFFFFFFFu),
					static_cast<std::uint32_t>(packed >> 32), typesQuery.value(1).toLongLong());
			}
		}
		else
		{
			JUNUOLOG_WARN("analytics type query failed on {}: {}", target.table.toStdString(), queryError.toStdString());
			targetFailed = true;
		}
		if (failIfCancelled())
			return false;

		const bool collectKeywords = request.includeKeywords && !schema.textColumn.isEmpty();
		const bool collectEmojis = request.includeEmojis && !schema.textColumn.isEmpty();
		if (collectKeywords || collectEmojis)
		{
			const QString compressedSelect = schema.compressedColumn.isEmpty() ? QStringLiteral("NULL") : schema.compressedColumn;
			const QString compressionTypeSelect = schema.compressionTypeColumn.isEmpty() ? QStringLiteral("0") : schema.compressionTypeColumn;
			const QString textSql = QStringLiteral("SELECT %1, %2, %3 FROM %4 WHERE %5 AND %6")
				.arg(schema.textColumn, compressedSelect, compressionTypeSelect, tableName, schema.textExpression(), whereClause);
			QSqlQuery textQuery(database);
			if (!ExecQuery(textQuery, textSql, target.talker, target.filterByTalker, &queryError))
			{
				JUNUOLOG_WARN("analytics text query failed on {}: {}", target.table.toStdString(), queryError.toStdString());
				if (collectKeywords)
					result.keywordsAvailable = false;
				if (collectEmojis)
					result.emojisAvailable = false;
				targetFailed = true;
			}
			else
			{
				if (failIfCancelled())
					return false;
				std::int64_t rowIndex = 0;
				while (textQuery.next())
				{
					++rowIndex;
					if (rowIndex > gs_keywordRowLimit)
					{
						if (collectKeywords)
							result.keywordsTruncated = true;
						if (collectEmojis)
							result.emojisTruncated = true;
						JUNUOLOG_INFO("analytics text scan reached the limit of {} rows on {}", gs_keywordRowLimit, target.table.toStdString());
						break;
					}
					if ((rowIndex % gs_progressLogRows) == 0)
					{
						JUNUOLOG_INFO("analytics text scan processed {} rows on {}", rowIndex, target.table.toStdString());
					}
					if ((rowIndex % gs_cancelCheckRows) == 0 && failIfCancelled())
						return false;
					QString decodeError;
					QString text;
					if (schema.singleTable)
						text = JPayloadDecoder::decodeV3(textQuery.value(0).toString(), textQuery.value(1).toByteArray(), &decodeError);
					else
						text = JPayloadDecoder::decodeV4(textQuery.value(0), textQuery.value(1), textQuery.value(2).toInt(), &decodeError);
					if (!decodeError.isEmpty())
					{
						++result.skippedRows;
						continue;
					}
					text = text.trimmed();
					if (text.isEmpty())
						continue;
					if (collectEmojis)
						collector.emojis().feed(text);
					if (!collectKeywords)
						continue;
					if (text.contains(QLatin1Char('<')) || text.contains(QLatin1String("wxid_")))
						continue;
					if (text.size() > gs_maxKeywordTextLength)
						text = text.left(gs_maxKeywordTextLength);
					collector.keywords().feed(text);
				}
			}
		}
		if (targetFailed)
		{
			++result.failedTables;
			result.partial = true;
		}
	}
	const std::uint32_t scannedTables = result.scannedTables;
	const std::uint32_t skippedTables = result.skippedTables;
	const std::uint32_t skippedRows = result.skippedRows;
	const bool sentAvailable = result.sentAvailable;
	const bool keywordsAvailable = result.keywordsAvailable;
	const bool keywordsTruncated = result.keywordsTruncated;
	const bool emojisAvailable = result.emojisAvailable;
	const bool emojisTruncated = result.emojisTruncated;
	const bool partial = result.partial;
	const std::uint32_t failedTables = result.failedTables;
	collector.finish(&result);
	result.scannedTables = scannedTables;
	result.skippedTables = skippedTables;
	result.skippedRows = skippedRows;
	result.sentAvailable = sentAvailable;
	result.keywordsAvailable = keywordsAvailable;
	result.keywordsTruncated = result.keywordsTruncated || keywordsTruncated;
	result.emojisAvailable = emojisAvailable;
	result.emojisTruncated = result.emojisTruncated || emojisTruncated;
	result.partial = partial;
	result.failedTables = failedTables;
	*report = result;
	return true;
}
