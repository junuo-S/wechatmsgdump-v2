#include "view/analytics/analyticsschema.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>

#include "view/database/sqliteconnection.h"

static const char *kMessageTablePrefix = "Msg_";

static bool HasColumns(const JSqliteConnection &connection, const QString &table, const QStringList &required, QString *errorMessage)
{
	QStringList columns;
	if (!connection.getColumnNames(table, &columns, errorMessage))
		return false;
	for (const QString &column : required)
	{
		if (!columns.contains(column, Qt::CaseInsensitive))
			return false;
	}
	return true;
}

static bool TableExists(const JSqliteConnection &connection, const QString &table, QString *errorMessage)
{
	bool exists = false;
	if (!connection.hasTable(table, &exists, errorMessage))
		return false;
	return exists;
}

static QString FirstMessageTable(const JSqliteConnection &connection, QString *errorMessage)
{
	QStringList tables;
	if (!connection.getTableNames(&tables, errorMessage))
		return QString();
	for (const QString &table : tables)
	{
		if (table.startsWith(QLatin1String(kMessageTablePrefix)))
			return table;
	}
	return QString();
}

JAnalyticsSchema JAnalyticsSchema::probe(const JSqliteConnection &connection, WeChatVersion version, QString *errorMessage)
{
	JAnalyticsSchema schema;
	schema.version = version;
	if (version == WeChatVersion::V39Version)
	{
		if (!TableExists(connection, QStringLiteral("MSG"), errorMessage) || !HasColumns(connection, QStringLiteral("MSG"),
				{QStringLiteral("CreateTime"), QStringLiteral("Type"), QStringLiteral("SubType"), QStringLiteral("IsSender"),
					QStringLiteral("StrContent")}, errorMessage))
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("未找到消息表，无法统计");
			return schema;
		}
		schema.singleTable = true;
		schema.timeColumn = QStringLiteral("CreateTime");
		schema.talkerColumn = QStringLiteral("StrTalker");
		schema.typeExpression =
			QStringLiteral("((Type & 0x7FFFFFFF) | ((SubType & 0xFFFFFFFF) << 32))");
		schema.selfColumn = QStringLiteral("IsSender");
		schema.sentAvailable = true;
		schema.textColumn = QStringLiteral("StrContent");
		schema.compressedColumn = QStringLiteral("CompressContent");
		schema.valid = true;
		return schema;
	}
	if (version != WeChatVersion::V4Version)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("数据库版本未知，无法统计");
		return schema;
	}
	const QString sampleTable = FirstMessageTable(connection, errorMessage);
	if (sampleTable.isEmpty() || !HasColumns(connection, sampleTable,
			{QStringLiteral("create_time"), QStringLiteral("local_type"), QStringLiteral("real_sender_id"), QStringLiteral("message_content")},
			errorMessage))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("未找到消息表，无法统计");
		return schema;
	}
	schema.singleTable = false;
	schema.timeColumn = QStringLiteral("create_time");
	schema.typeExpression = QStringLiteral("((local_type & 0x7FFFFFFF) | ((local_type >> 31) << 32))");
	schema.selfColumn = QStringLiteral("real_sender_id");
	schema.textColumn = QStringLiteral("message_content");
	schema.compressedColumn = QStringLiteral("compress_content");
	schema.compressionTypeColumn = QStringLiteral("WCDB_CT_message_content");
	if (TableExists(connection, QStringLiteral("wmd_sender"), errorMessage) && HasColumns(connection, QStringLiteral("wmd_sender"),
			{QStringLiteral("table_name"), QStringLiteral("local_id"), QStringLiteral("user_name")}, errorMessage))
	{
		schema.selfSource = JAnalyticsSelfSource::SenderTable;
	}
	else if (TableExists(connection, QStringLiteral("name2id"), errorMessage) &&
		HasColumns(connection, QStringLiteral("name2id"), {QStringLiteral("username")}, errorMessage))
	{
		schema.selfSource = JAnalyticsSelfSource::Name2Id;
	}
	else
	{
		schema.selfSource = JAnalyticsSelfSource::None;
	}
	schema.sentAvailable = schema.selfSource != JAnalyticsSelfSource::None;
	schema.valid = true;
	return schema;
}

static QString QuoteName(const QString &name)
{
	QString escaped = name;
	escaped.replace(QLatin1Char('"'), QLatin1String("\"\""));
	return QLatin1Char('"') + escaped + QLatin1Char('"');
}

static QString QuoteLiteral(const QString &value)
{
	QString escaped = value;
	escaped.replace(QLatin1Char('\''), QLatin1String("''"));
	return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

QSet<std::int64_t> JAnalyticsSchema::selfIdsFor(const JSqliteConnection &connection, const QString &table,
	const QString &talker, const QString &selfUserName) const
{
	QSet<std::int64_t> ids;
	if (version != WeChatVersion::V4Version)
		return ids;
	if (!selfUserName.isEmpty())
	{
		QSqlQuery query(connection.database());
		if (selfSource == JAnalyticsSelfSource::SenderTable)
		{
			query.prepare(QStringLiteral("SELECT local_id FROM wmd_sender WHERE table_name = ? AND user_name = ?"));
			query.addBindValue(table);
			query.addBindValue(selfUserName);
		}
		else if (selfSource == JAnalyticsSelfSource::Name2Id)
		{
			query.prepare(QStringLiteral("SELECT n.rowid FROM name2id AS n WHERE n.username = ? AND EXISTS ("
			                          "SELECT 1 FROM %1 AS m WHERE m.real_sender_id = n.rowid)")
			                  .arg(QuoteName(table)));
			query.addBindValue(selfUserName);
		}
		else
		{
			return ids;
		}
		if (!query.exec())
			return ids;
		while (query.next())
			ids.insert(query.value(0).toLongLong());
		return ids;
	}
	if (selfSource != JAnalyticsSelfSource::Name2Id || talker.isEmpty() || talker.endsWith(QLatin1String("@chatroom")) ||
		talker.startsWith(QLatin1String("gh_")) || talker.endsWith(QLatin1String("@openim")))
		return ids;
	QSqlQuery talkerQuery(connection.database());
	talkerQuery.prepare(QStringLiteral("SELECT rowid FROM name2id WHERE username = ?"));
	talkerQuery.addBindValue(talker);
	if (!talkerQuery.exec() || !talkerQuery.next())
		return ids;
	const std::int64_t talkerId = talkerQuery.value(0).toLongLong();
	QSqlQuery senderQuery(connection.database());
	if (!senderQuery.exec(QStringLiteral("SELECT DISTINCT real_sender_id FROM %1 WHERE real_sender_id IS NOT NULL")
	                          .arg(QuoteName(table))))
		return ids;
	QSet<std::int64_t> senders;
	while (senderQuery.next())
		senders.insert(senderQuery.value(0).toLongLong());
	if (senders.size() == 2 && senders.contains(talkerId))
	{
		for (std::int64_t id : senders)
		{
			if (id != talkerId)
				ids.insert(id);
		}
	}
	return ids;
}

bool JAnalyticsSchema::senderMapAvailable(const JSqliteConnection &connection, const QString &table)
{
	QSqlQuery query(connection.database());
	query.prepare(QStringLiteral("SELECT 1 FROM wmd_sender WHERE table_name = ? LIMIT 1"));
	query.addBindValue(table);
	if (!query.exec())
		return false;
	return query.next();
}

QString JAnalyticsSchema::selfExpression(const QSet<std::int64_t> &selfIds) const
{
	if (version == WeChatVersion::V39Version)
		return QStringLiteral("(CASE WHEN IsSender IS NULL OR IsSender = 0 THEN 0 ELSE 1 END)");
	if (selfIds.isEmpty())
		return QStringLiteral("0");
	QStringList ids;
	ids.reserve(selfIds.size());
	for (std::int64_t id : selfIds)
		ids.append(QString::number(id));
	return QStringLiteral("(CASE WHEN real_sender_id IN (%1) THEN 1 ELSE 0 END)").arg(ids.join(QLatin1Char(',')));
}

QString JAnalyticsSchema::selfExpressionFor(const JSqliteConnection &connection, const QString &table, const QString &talker,
	const QString &selfUserName, bool *selfKnown) const
{
	if (selfKnown != nullptr)
		*selfKnown = true;
	if (version == WeChatVersion::V39Version)
		return selfExpression(QSet<std::int64_t>());
	if (selfSource == JAnalyticsSelfSource::SenderTable && !selfUserName.isEmpty())
	{
		if (selfKnown != nullptr)
			*selfKnown = senderMapAvailable(connection, table);
		return QStringLiteral("(CASE WHEN real_sender_id IN (SELECT local_id FROM wmd_sender WHERE table_name = %1 AND user_name = %2) THEN 1 ELSE 0 END)")
			.arg(QuoteLiteral(table), QuoteLiteral(selfUserName));
	}
	const QSet<std::int64_t> selfIds = selfIdsFor(connection, table, talker, selfUserName);
	if (selfKnown != nullptr)
		*selfKnown = version != WeChatVersion::V4Version || !selfIds.isEmpty() ||
			(!selfUserName.isEmpty() && senderMapAvailable(connection, table));
	return selfExpression(selfIds);
}

QString JAnalyticsSchema::textExpression() const
{
	return QStringLiteral("((%1) & 0xFFFFFFFF) = 1").arg(typeExpression);
}
