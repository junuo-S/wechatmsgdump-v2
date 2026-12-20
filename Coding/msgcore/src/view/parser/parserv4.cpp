#include "view/parser/parserv4.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVariant>

#include <algorithm>
#include <queue>
#include <vector>

#include "base/sql_identifier.h"
#include "view/codec/payloaddecoder.h"
#include "view/common/contactclassifier.h"
#include "view/common/messageclassifier.h"
#include "view/common/previewbuilder.h"

#include "view/parser/chatroomroster.h"
#include "view/parser/parserfactory.h"

static const char *kMessageColumns = "local_id, server_id, create_time, local_type, real_sender_id, message_content, compress_content, WCDB_CT_message_content";

JParserV4::JParserV4(JSqliteConnection *connection)
	: JDatabaseParser(connection)
{
}

WeChatVersion JParserV4::version() const
{
	return WeChatVersion::V4Version;
}

QString JParserV4::tableNameForTalker(const QString &talker)
{
	const QByteArray digest = QCryptographicHash::hash(talker.toUtf8(), QCryptographicHash::Md5).toHex();
	return QStringLiteral("Msg_") + QString::fromLatin1(digest);
}

bool JParserV4::initialize(QString *errorMessage)
{
	if (!loadNameToId(errorMessage))
		return false;
	if (isCancelled())
		return false;
	if (!buildTableMap(errorMessage))
		return false;
	if (isCancelled())
		return false;
	if (!loadContactsTable(errorMessage))
		return false;
	if (isCancelled())
		return false;
	detectSelfUserName();
	if (!loadSenderNames(errorMessage))
		return false;
	detectSelfBySenders();
	if (isCancelled())
		return false;
	m_totalMessages = -1;
	return true;
}

bool JParserV4::loadContactsTable(QString *errorMessage)
{
	QHash<QString, JViewContact> contacts;
	QSqlQuery query(connection().database());
	const bool classified = query.exec(
	    QStringLiteral("SELECT id, username, alias, remark, nick_name, local_type, flag, verify_flag FROM contact"));
	if (!classified && !query.exec(QStringLiteral("SELECT id, username, alias, remark, nick_name FROM contact")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取联系人失败");
		return false;
	}
	while (query.next())
	{
		if (isCancelled())
			return false;
		JViewContact contact;
		contact.userName = query.value(1).toString();
		if (contact.userName.isEmpty())
			continue;
		contact.alias = query.value(2).toString();
		contact.remark = query.value(3).toString();
		contact.name = query.value(4).toString();
		const std::int32_t localType = classified ? query.value(5).toInt() : 0;
		const std::int32_t flag = classified ? query.value(6).toInt() : 0;
		const std::int32_t verifyFlag = classified ? query.value(7).toInt() : 0;
		contact.category = JContactClassifier::classifyV4(contact.userName, localType, flag, verifyFlag,
		    !contact.remark.isEmpty());
		contact.hasChatHistory = m_allMessageTables.contains(tableNameForTalker(contact.userName));
		contacts.insert(contact.userName, contact);
	}
	setContacts(contacts);
	return true;
}

bool JParserV4::loadNameToId(QString *errorMessage)
{
	QSqlQuery query(connection().database());
	if (!query.exec(QStringLiteral("SELECT rowid, username FROM name2id")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取联系人索引失败");
		return false;
	}
	while (query.next())
	{
		if (isCancelled())
			return false;
		const std::int64_t id = query.value(0).toLongLong();
		const QString userName = query.value(1).toString();
		if (!userName.isEmpty())
			m_idToUserName.insert(id, userName);
	}
	return true;
}

bool JParserV4::loadSenderNames(QString *errorMessage)
{
	m_senderNames.clear();
	bool exists = false;
	if (!connection().hasTable(QStringLiteral("wmd_sender"), &exists, errorMessage))
		return false;
	if (exists)
		return loadSenderNamesFromTable(errorMessage);
	loadSenderNamesFromShards();
	return true;
}

bool JParserV4::loadSenderNamesFromTable(QString *errorMessage)
{
	QSqlQuery query(connection().database());
	if (!query.exec(QStringLiteral("SELECT table_name, local_id, user_name FROM wmd_sender")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取发送者索引失败");
		return false;
	}
	while (query.next())
	{
		if (isCancelled())
			return false;
		const QString userName = query.value(2).toString();
		if (userName.isEmpty())
			continue;
		m_senderNames[query.value(0).toString()].insert(query.value(1).toLongLong(), userName);
	}
	return true;
}

void JParserV4::loadSenderNamesFromShards()
{
	const QString directory = QFileInfo(connection().filePath()).absolutePath() + QStringLiteral("/db_storage/message");
	QDir shardDirectory(directory);
	if (!shardDirectory.exists())
		return;
	const QStringList files = shardDirectory.entryList(QStringList() << QStringLiteral("*.db"), QDir::Files, QDir::Name);
	for (const QString &file : files)
	{
		if (isCancelled())
			return;
		JSqliteConnection shard;
		QString errorMessage;
		if (!shard.open(shardDirectory.filePath(file), &errorMessage))
			continue;
		bool hasNames = false;
		if (!shard.hasTable(QStringLiteral("Name2Id"), &hasNames, &errorMessage) || !hasNames)
			continue;
		loadShardSenders(shard);
	}
}

void JParserV4::loadShardSenders(const JSqliteConnection &shard)
{
	QHash<std::int64_t, QString> names;
	QSqlQuery nameQuery(shard.database());
	if (!nameQuery.exec(QStringLiteral("SELECT rowid, user_name FROM Name2Id")))
		return;
	while (nameQuery.next())
	{
		const QString userName = nameQuery.value(1).toString();
		if (!userName.isEmpty())
			names.insert(nameQuery.value(0).toLongLong(), userName);
	}
	if (names.isEmpty())
		return;
	QStringList tables;
	QString errorMessage;
	if (!shard.getTableNames(&tables, &errorMessage))
		return;
	for (const QString &table : tables)
	{
		if (!table.startsWith(QStringLiteral("Msg_")) || !m_allMessageTables.contains(table))
			continue;
		QSqlQuery rangeQuery(shard.database());
		const QString rangeSql = QStringLiteral("SELECT MIN(create_time), MAX(create_time) FROM ") + QuoteIdentifier(table);
		if (!rangeQuery.exec(rangeSql) || !rangeQuery.next())
			continue;
		const std::int64_t fromTime = rangeQuery.value(0).toLongLong();
		const std::int64_t toTime = rangeQuery.value(1).toLongLong();
		if (fromTime <= 0 || toTime < fromTime)
			continue;
		JSenderRange range;
		range.fromTime = fromTime;
		range.toTime = toTime;
		QSqlQuery senderQuery(shard.database());
		const QString senderSql = QStringLiteral("SELECT DISTINCT real_sender_id FROM ") + QuoteIdentifier(table);
		if (!senderQuery.exec(senderSql))
			continue;
		while (senderQuery.next())
		{
			const std::int64_t localId = senderQuery.value(0).toLongLong();
			const QString userName = names.value(localId);
			if (!userName.isEmpty())
				range.names.insert(localId, userName);
		}
		if (range.names.isEmpty())
			continue;
		m_shardTables.insert(table);
		QList<JSenderRange> &ranges = m_senderRanges[table];
		bool overlaps = false;
		for (const JSenderRange &existing : ranges)
		{
			if (range.fromTime <= existing.toTime && existing.fromTime <= range.toTime)
			{
				overlaps = true;
				break;
			}
		}
		if (!overlaps)
			ranges.append(range);
	}
}

QString JParserV4::senderFor(const QString &table, std::int64_t createTime, std::int64_t senderId) const
{
	const auto iterator = m_senderRanges.constFind(table);
	if (iterator != m_senderRanges.constEnd())
	{
		for (const JSenderRange &range : iterator.value())
		{
			if (createTime < range.fromTime || createTime > range.toTime)
				continue;
			const QString rangeName = range.names.value(senderId);
			if (!rangeName.isEmpty())
				return rangeName;
		}
	}
	const QString userName = m_senderNames.value(table).value(senderId);
	if (!userName.isEmpty())
		return userName;
	if (m_shardTables.contains(table))
		return QString();
	return m_idToUserName.value(senderId);
}


bool JParserV4::buildTableMap(QString *errorMessage)
{
	QStringList tables;
	if (!connection().getTableNames(&tables, errorMessage))
		return false;
	m_allMessageTables.clear();
	for (const QString &table : tables)
	{
		if (table.startsWith(QStringLiteral("Msg_")))
			m_allMessageTables.insert(table);
	}
	m_talkerToTable.clear();
	m_tableToTalker.clear();
	QSqlQuery query(connection().database());
	if (!query.exec(QStringLiteral("SELECT username FROM SessionTable")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取会话列表失败");
		return false;
	}
	while (query.next())
	{
		if (isCancelled())
			return false;
		const QString talker = query.value(0).toString();
		if (talker.isEmpty())
			continue;
		const QString table = tableNameForTalker(talker);
		if (!m_allMessageTables.contains(table))
			continue;
		m_talkerToTable.insert(talker, table);
		m_tableToTalker.insert(table, talker);
	}
	if (isCancelled())
		return false;
	m_orphanTables = static_cast<std::uint32_t>(m_allMessageTables.size() - m_tableToTalker.size());
	return true;
}

QString JParserV4::tableForTalker(const QString &talker) const
{
	return m_talkerToTable.value(talker);
}

QString JParserV4::talkerForTable(const QString &table) const
{
	return m_tableToTalker.value(table);
}

void JParserV4::detectSelfUserName()
{
	QString path = QDir::fromNativeSeparators(connection().filePath());
	const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
	for (int index = 1; index < parts.size(); ++index)
	{
		if (parts.at(index) != QStringLiteral("decrypted"))
			continue;
		const QString candidate = parts.at(index - 1);
		if (contactMap().contains(candidate))
			setSelfUserName(candidate);
		return;
	}
	QSqlQuery marker(connection().database());
	if (!marker.exec(QStringLiteral("SELECT user_name FROM wmd_self LIMIT 1")) || !marker.next())
		return;
	const QString candidate = marker.value(0).toString();
	if (!candidate.isEmpty())
		setSelfUserName(candidate);
}

void JParserV4::detectSelfBySenders()
{
	if (!selfUserName().isEmpty())
		return;
	QHash<QString, int> votes;
	int inspected = 0;
	for (auto it = m_talkerToTable.cbegin(); it != m_talkerToTable.cend() && inspected < 30; ++it)
	{
		if (isCancelled())
			return;
		const QString talker = it.key();
		if (talker.endsWith(QStringLiteral("@chatroom")) || talker.startsWith(QStringLiteral("gh_")))
			continue;
		++inspected;
		QSqlQuery query(connection().database());
		const QString sql = QStringLiteral("SELECT DISTINCT real_sender_id FROM %1 LIMIT 5").arg(QuoteIdentifier(it.value()));
		if (!query.exec(sql))
			continue;
		while (query.next())
		{
			if (isCancelled())
				return;
			const std::int64_t id = query.value(0).toLongLong();
			const QString userName = m_idToUserName.value(id);
			if (userName.isEmpty() || userName == talker)
				continue;
			if (!userName.startsWith(QStringLiteral("wxid_")))
				continue;
			votes[userName] += 1;
		}
	}
	if (isCancelled())
		return;
	QString best;
	int bestVotes = 0;
	for (auto it = votes.cbegin(); it != votes.cend(); ++it)
	{
		if (it.value() > bestVotes)
		{
			best = it.key();
			bestVotes = it.value();
		}
	}
	if (bestVotes >= 2)
		setSelfUserName(best);
}

QString JParserV4::decodePayload(const QVariant &content, const QVariant &compressed, int compressionType) const
{
	QString errorMessage;
	return JPayloadDecoder::decodeV4(content, compressed, compressionType, &errorMessage);
}

JViewMessage JParserV4::decodeRow(const QSqlQuery &query, const QString &talker) const
{
	const std::int64_t localId = query.value(0).toLongLong();
	const std::int64_t serverId = query.value(1).toLongLong();
	const std::int64_t createTime = query.value(2).toLongLong();
	const quint64 localType = query.value(3).toULongLong();
	const std::uint32_t rawType = static_cast<std::uint32_t>(localType & 0x7FFFFFFFULL);
	const std::uint32_t subType = static_cast<std::uint32_t>(localType >> 31);
	const std::int64_t senderId = query.value(4).toLongLong();
	const QString payload = decodePayload(query.value(5), query.value(6), query.value(7).toInt());
	const QString sender = senderFor(tableForTalker(talker), createTime, senderId);
	const QString self = selfUserName();
	bool isSelf = false;
	if (!self.isEmpty())
		isSelf = sender == self;
	else if (!JMessageClassifier::isGroupTalker(talker))
		isSelf = !sender.isEmpty() && sender != talker;
	return makeMessage(rawType, subType, payload, talker, sender, isSelf, createTime, localId, serverId);
}

static bool CountMessageRows(QSqlDatabase database, const QStringList &tables, QHash<QString, int> *counts)
{
	const int chunkSize = 100;
	for (int offset = 0; offset < tables.size(); offset += chunkSize)
	{
		QStringList parts;
		for (const QString &table : tables.mid(offset, chunkSize))
		{
			parts.append(QStringLiteral("SELECT %1 AS table_name, COUNT(*) AS row_count FROM %2")
			                 .arg(QuoteLiteral(table), QuoteIdentifier(table)));
		}
		QSqlQuery query(database);
		if (!query.exec(parts.join(QStringLiteral(" UNION ALL "))))
			return false;
		while (query.next())
			counts->insert(query.value(0).toString(), query.value(1).toInt());
	}
	return true;
}

bool JParserV4::loadConversations(QList<JViewConversation> *conversations, QString *errorMessage)
{
	if (conversations == nullptr)
		return false;
	QSqlQuery query(connection().database());
	const QString sql = QStringLiteral("SELECT username, unread_count, is_hidden, summary, sort_timestamp, last_timestamp, "
		"last_msg_type, last_msg_sub_type FROM SessionTable");
	if (!query.exec(sql))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取会话列表失败");
		return false;
	}
	QList<JViewConversation> result;
	QSet<QString> countedTables;
	QStringList tables;
	while (query.next())
	{
		if (isCancelled())
			return false;
		const QString talker = query.value(0).toString();
		if (talker.isEmpty())
			continue;
		JViewConversation conversation;
		conversation.talker = talker;
		conversation.type = JMessageClassifier::conversationType(talker);
		conversation.name = displayName(talker);
		conversation.unreadCount = query.value(1).toInt();
		conversation.hidden = query.value(2).toInt() != 0;
		conversation.preview = query.value(3).toString();
		const std::int64_t sortTime = query.value(4).toLongLong();
		const std::int64_t lastTime = query.value(5).toLongLong();
		conversation.lastTime = sortTime != 0 ? sortTime : lastTime;
		if (conversation.preview.isEmpty())
		{
			const std::uint32_t lastType = query.value(6).toUInt();
			const std::uint32_t lastSubType = query.value(7).toUInt();
			if (lastType != 0)
			{
				JViewMessage preview;
				preview.rawType = lastType;
				preview.rawSubType = lastSubType;
				preview.type = JMessageClassifier::classify(lastType, lastSubType);
				conversation.preview = JPreviewBuilder::build(preview);
			}
		}
		const QString messageTable = tableForTalker(talker);
		if (!messageTable.isEmpty() && !countedTables.contains(messageTable))
		{
			countedTables.insert(messageTable);
			tables.append(messageTable);
		}
		result.push_back(conversation);
	}
	if (!tables.isEmpty())
	{
		QHash<QString, int> counts;
		if (CountMessageRows(connection().database(), tables, &counts) && !isCancelled())
		{
			for (JViewConversation &conversation : result)
				conversation.messageCount = counts.value(tableForTalker(conversation.talker), 0);
		}
	}
	if (isCancelled())
		return false;
	std::sort(result.begin(), result.end(), [this](const JViewConversation &left, const JViewConversation &right) {
		const bool leftHasMessages = m_talkerToTable.contains(left.talker);
		const bool rightHasMessages = m_talkerToTable.contains(right.talker);
		if (leftHasMessages != rightHasMessages)
			return leftHasMessages;
		if (left.lastTime != right.lastTime)
			return left.lastTime > right.lastTime;
		return left.name < right.name;
	});
	if (isCancelled())
		return false;
	m_conversationMap.clear();
	for (const JViewConversation &conversation : result)
		m_conversationMap.insert(conversation.talker, conversation);
	*conversations = result;
	return true;
}

bool JParserV4::loadMessages(const QString &talker, const JViewMessageQuery &query, QList<JViewMessage> *messages,
	JViewMessagePage *page, QString *errorMessage)
{
	if (messages == nullptr || page == nullptr)
		return false;
	*messages = QList<JViewMessage>();
	*page = JViewMessagePage();
	const QString table = tableForTalker(talker);
	if (table.isEmpty())
		return true;
	if (query.limit > JViewLimits::MaxMessagePageSize)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("请求数量超过上限");
		return false;
	}
	const std::uint32_t limit = query.limit == 0 ? JViewLimits::DefaultMessagePageSize : query.limit;
	const QString quoted = QuoteIdentifier(table);
	QString sql = QStringLiteral("SELECT %1 FROM %2 WHERE 1 = 1").arg(QLatin1String(kMessageColumns), quoted);
	if (query.beforeTime > 0 || query.beforeLocalId > 0)
		sql += QStringLiteral(" AND (create_time < ? OR (create_time = ? AND local_id < ?))");
	sql += QStringLiteral(" ORDER BY create_time DESC, local_id DESC LIMIT ?");
	QSqlQuery sqlQuery(connection().database());
	if (!sqlQuery.prepare(sql))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	if (query.beforeTime > 0 || query.beforeLocalId > 0)
	{
		sqlQuery.addBindValue(query.beforeTime);
		sqlQuery.addBindValue(query.beforeTime);
		sqlQuery.addBindValue(query.beforeLocalId);
	}
	sqlQuery.addBindValue(static_cast<int>(limit) + 1);
	if (!sqlQuery.exec())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	QList<JViewMessage> pageMessages;
	while (sqlQuery.next())
	{
		if (isCancelled())
			return false;
		pageMessages.push_back(decodeRow(sqlQuery, talker));
	}
	const bool hasOlder = pageMessages.size() > static_cast<int>(limit);
	if (hasOlder)
		pageMessages.removeLast();
	std::reverse(pageMessages.begin(), pageMessages.end());
	page->hasOlder = hasOlder;
	page->loaded = static_cast<std::uint32_t>(pageMessages.size());
	*messages = pageMessages;
	return true;
}

bool JParserV4::loadMessagesAround(const QString &talker, std::int64_t createTime, std::int64_t localId,
	std::uint32_t radius, QList<JViewMessage> *messages, QString *errorMessage)
{
	if (messages == nullptr)
		return false;
	*messages = QList<JViewMessage>();
	const QString table = tableForTalker(talker);
	if (table.isEmpty())
		return true;
	if (radius > JViewLimits::MaxAroundRadius)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("请求数量超过上限");
		return false;
	}
	const std::uint32_t limit = radius == 0 ? JViewLimits::DefaultAroundRadius : radius;
	const QString quoted = QuoteIdentifier(table);
	const QString columns = QLatin1String(kMessageColumns);
	QSqlQuery beforeQuery(connection().database());
	const QString beforeSql = QStringLiteral("SELECT %1 FROM %2 WHERE (create_time < ? OR (create_time = ? AND local_id < ?)) "
		"ORDER BY create_time DESC, local_id DESC LIMIT ?").arg(columns, quoted);
	if (!beforeQuery.prepare(beforeSql))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	beforeQuery.addBindValue(createTime);
	beforeQuery.addBindValue(createTime);
	beforeQuery.addBindValue(localId);
	beforeQuery.addBindValue(static_cast<int>(limit));
	if (!beforeQuery.exec())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	QList<JViewMessage> result;
	while (beforeQuery.next())
	{
		if (isCancelled())
			return false;
		result.push_front(decodeRow(beforeQuery, talker));
	}
	if (isCancelled())
		return false;
	QSqlQuery targetQuery(connection().database());
	const QString targetSql = QStringLiteral("SELECT %1 FROM %2 WHERE create_time = ? AND local_id = ? LIMIT 1").arg(columns, quoted);
	if (targetQuery.prepare(targetSql))
	{
		targetQuery.addBindValue(createTime);
		targetQuery.addBindValue(localId);
		if (targetQuery.exec() && targetQuery.next())
			result.push_back(decodeRow(targetQuery, talker));
	}
	if (isCancelled())
		return false;
	QSqlQuery afterQuery(connection().database());
	const QString afterSql = QStringLiteral("SELECT %1 FROM %2 WHERE (create_time > ? OR (create_time = ? AND local_id > ?)) "
		"ORDER BY create_time ASC, local_id ASC LIMIT ?").arg(columns, quoted);
	if (!afterQuery.prepare(afterSql))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	afterQuery.addBindValue(createTime);
	afterQuery.addBindValue(createTime);
	afterQuery.addBindValue(localId);
	afterQuery.addBindValue(static_cast<int>(limit));
	if (!afterQuery.exec())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	while (afterQuery.next())
	{
		if (isCancelled())
			return false;
		result.push_back(decodeRow(afterQuery, talker));
	}
	if (isCancelled())
		return false;
	*messages = result;
	return true;
}

bool JParserV4::countMessages(const QString &talker, std::int32_t *count, QString *errorMessage)
{
	if (count == nullptr)
		return false;
	*count = 0;
	const QString table = tableForTalker(talker);
	if (table.isEmpty())
		return true;
	QSqlQuery query(connection().database());
	if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM ") + QuoteIdentifier(table)))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("统计消息数量失败");
		return false;
	}
	if (!query.next())
		return false;
	*count = query.value(0).toInt();
	return true;
}

bool JParserV4::searchMessages(const QString &keyword, const QString &talker, std::uint32_t limit, QList<JViewSearchHit> *hits, QString *errorMessage)
{
	if (hits == nullptr)
		return false;
	*hits = QList<JViewSearchHit>();
	if (keyword.isEmpty())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("请输入搜索关键词");
		return false;
	}
	if (limit > JViewLimits::MaxSearchLimit)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("请求数量超过上限");
		return false;
	}
	const std::uint32_t capped = limit == 0 ? JViewLimits::DefaultSearchLimit : limit;
	QString escaped = keyword;
	escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
	escaped.replace(QLatin1Char('%'), QStringLiteral("\\%"));
	escaped.replace(QLatin1Char('_'), QStringLiteral("\\_"));
	const QString pattern = QStringLiteral("%") + escaped + QStringLiteral("%");
	QStringList tables;
	if (!talker.isEmpty())
	{
		const QString table = tableForTalker(talker);
		if (!table.isEmpty())
			tables.append(table);
	}
	else
	{
		tables = m_tableToTalker.keys();
		tables.sort();
	}
	const auto newer = [](const JViewSearchHit &left, const JViewSearchHit &right) {
		if (left.createTime != right.createTime)
			return left.createTime > right.createTime;
		if (left.localId != right.localId)
			return left.localId > right.localId;
		return left.talker < right.talker;
	};
	std::priority_queue<JViewSearchHit, std::vector<JViewSearchHit>, decltype(newer)> pending(newer);
	for (const QString &table : tables)
	{
		if (isCancelled())
			return false;
		const QString hitTalker = talkerForTable(table);
		QSqlQuery query(connection().database());
		const QString realSql = QStringLiteral("SELECT local_id, create_time, local_type, real_sender_id, message_content, "
			"compress_content, WCDB_CT_message_content FROM %1 WHERE (typeof(message_content) = 'text' AND "
			"message_content LIKE ? ESCAPE '\\') OR (typeof(message_content) = 'blob' AND length(message_content) > 0) "
			"OR (compress_content IS NOT NULL AND length(compress_content) > 0) ORDER BY create_time DESC").arg(QuoteIdentifier(table));
		if (!query.prepare(realSql))
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("搜索消息失败");
			return false;
		}
		query.addBindValue(pattern);
		if (!query.exec())
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("搜索消息失败");
			return false;
		}
		while (query.next())
		{
			if (isCancelled())
				return false;
			const std::int64_t localId = query.value(0).toLongLong();
			const std::int64_t createTime = query.value(1).toLongLong();
			const quint64 localType = query.value(2).toULongLong();
			const std::uint32_t rawType = static_cast<std::uint32_t>(localType & 0x7FFFFFFFULL);
			const std::uint32_t subType = static_cast<std::uint32_t>(localType >> 31);
			const std::int64_t senderId = query.value(3).toLongLong();
			const QString payload = decodePayload(query.value(4), query.value(5), query.value(6).toInt());
			if (!payload.contains(keyword, Qt::CaseInsensitive))
				continue;
			const QString sender = senderFor(table, createTime, senderId);
			const QString self = selfUserName();
			bool isSelf = false;
			if (!self.isEmpty())
				isSelf = sender == self;
			else if (!JMessageClassifier::isGroupTalker(hitTalker))
				isSelf = !sender.isEmpty() && sender != hitTalker;
			const JViewMessage message = makeMessage(rawType, subType, payload, hitTalker, sender, isSelf, createTime, localId, 0);
			JViewSearchHit hit;
			hit.talker = hitTalker;
			hit.conversationName = displayName(hitTalker);
			hit.preview = JPreviewBuilder::build(message);
			hit.createTime = createTime;
			hit.localId = localId;
			hit.rawType = rawType;
			hit.rawSubType = subType;
			if (pending.size() < capped)
				pending.push(hit);
			else if (newer(hit, pending.top()))
			{
				pending.pop();
				pending.push(hit);
			}
		}
	}
	if (isCancelled())
		return false;
	std::vector<JViewSearchHit> selected;
	selected.reserve(pending.size());
	while (!pending.empty())
	{
		selected.push_back(pending.top());
		pending.pop();
	}
	std::sort(selected.begin(), selected.end(), newer);
	hits->reserve(static_cast<qsizetype>(selected.size()));
	for (const JViewSearchHit &hit : selected)
		hits->append(hit);
	return true;
}

bool JParserV4::loadGroupMembers(const QString &room, QList<JViewGroupMember> *members, QString *errorMessage)
{
	if (members == nullptr)
		return false;
	*members = QList<JViewGroupMember>();
	if (appendMembersFromRoomBuffer(room, members))
	{
		if (isCancelled())
			return false;
		return true;
	}
	if (isCancelled())
		return false;
	if (appendMembersFromMemberTable(room, members))
	{
		if (isCancelled())
			return false;
		return true;
	}
	if (isCancelled())
		return false;
	return appendMembersFromIdIndex(room, members, errorMessage);
}

bool JParserV4::appendMembersFromRoomBuffer(const QString &room, QList<JViewGroupMember> *members)
{
	QStringList columns;
	if (!connection().getColumnNames(QStringLiteral("chat_room"), &columns, nullptr))
		return false;
	if (!columns.contains(QStringLiteral("ext_buffer")))
		return false;
	QSqlQuery query(connection().database());
	if (!query.prepare(QStringLiteral("SELECT ext_buffer FROM chat_room WHERE username = ?")))
		return false;
	query.addBindValue(room);
	if (!query.exec() || !query.next())
		return false;
	const QList<JChatRoomRosterEntry> roster = JParseChatRoomRoster(query.value(0).toByteArray());
	if (roster.isEmpty())
		return false;
	QSet<QString> seen;
	for (const JChatRoomRosterEntry &entry : roster)
	{
		if (isCancelled())
			return false;
		if (entry.userName.isEmpty() || seen.contains(entry.userName))
			continue;
		seen.insert(entry.userName);
		JViewGroupMember member;
		member.userName = entry.userName;
		member.name = entry.nickName.isEmpty() ? displayName(entry.userName) : entry.nickName;
		member.hasChatHistory = m_allMessageTables.contains(tableNameForTalker(entry.userName));
		members->push_back(member);
	}
	if (isCancelled())
		return false;
	return !members->isEmpty();
}

bool JParserV4::appendMembersFromMemberTable(const QString &room, QList<JViewGroupMember> *members)
{
	bool exists = false;
	if (!connection().hasTable(QStringLiteral("wmd_member"), &exists, nullptr) || !exists)
		return false;
	QSqlQuery query(connection().database());
	if (!query.prepare(QStringLiteral("SELECT member_name FROM wmd_member WHERE room_name = ?")))
		return false;
	query.addBindValue(room);
	if (!query.exec())
		return false;
	QSet<QString> seen;
	while (query.next())
	{
		if (isCancelled())
			return false;
		const QString userName = query.value(0).toString();
		if (userName.isEmpty() || seen.contains(userName))
			continue;
		seen.insert(userName);
		JViewGroupMember member;
		member.userName = userName;
		member.name = displayName(userName);
		member.hasChatHistory = m_allMessageTables.contains(tableNameForTalker(userName));
		members->push_back(member);
	}
	if (isCancelled())
		return false;
	return !members->isEmpty();
}

bool JParserV4::appendMembersFromIdIndex(const QString &room, QList<JViewGroupMember> *members, QString *errorMessage)
{
	QSqlQuery roomQuery(connection().database());
	if (!roomQuery.prepare(QStringLiteral("SELECT id FROM chat_room WHERE username = ?")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取群成员失败");
		return false;
	}
	roomQuery.addBindValue(room);
	if (!roomQuery.exec() || !roomQuery.next())
		return true;
	const std::int64_t roomId = roomQuery.value(0).toLongLong();
	QSqlQuery memberQuery(connection().database());
	if (!memberQuery.prepare(QStringLiteral("SELECT member_id FROM chatroom_member WHERE room_id = ?")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取群成员失败");
		return false;
	}
	memberQuery.addBindValue(roomId);
	if (!memberQuery.exec())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取群成员失败");
		return false;
	}
	QSet<QString> seen;
	while (memberQuery.next())
	{
		if (isCancelled())
			return false;
		const QString userName = m_idToUserName.value(memberQuery.value(0).toLongLong());
		if (userName.isEmpty() || seen.contains(userName))
			continue;
		seen.insert(userName);
		JViewGroupMember member;
		member.userName = userName;
		member.name = displayName(userName);
		member.hasChatHistory = m_allMessageTables.contains(tableNameForTalker(userName));
		members->push_back(member);
	}
	if (isCancelled())
		return false;
	return true;
}

bool JParserV4::loadAvatar(const QString &userName, QByteArray *image, QString *errorMessage)
{
	if (image == nullptr)
		return false;
	image->clear();
	QSqlQuery query(connection().database());
	if (!query.prepare(QStringLiteral("SELECT image_buffer FROM head_image WHERE username = ? ORDER BY update_time DESC LIMIT 1")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取头像失败");
		return false;
	}
	query.addBindValue(userName);
	if (!query.exec() || !query.next())
		return true;
	*image = query.value(0).toByteArray();
	return true;
}

bool JParserV4::totalMessages(std::int64_t *total, QString *errorMessage)
{
	if (total == nullptr)
		return false;
	if (m_totalMessages >= 0)
	{
		*total = m_totalMessages;
		return true;
	}
	std::int64_t sum = 0;
	QStringList tables = m_allMessageTables.values();
	tables.sort();
	for (const QString &table : tables)
	{
		if (isCancelled())
			return false;
		QSqlQuery query(connection().database());
		if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM ") + QuoteIdentifier(table)))
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("统计消息数量失败");
			return false;
		}
		if (query.next())
			sum += query.value(0).toLongLong();
		if (isCancelled())
			return false;
	}
	if (isCancelled())
		return false;
	m_totalMessages = sum;
	*total = sum;
	return true;
}

std::uint32_t JParserV4::orphanMessageTables() const
{
	return m_orphanTables;
}

JAnalyticsSource JParserV4::analyticsSource(const QString &talker) const
{
	JAnalyticsSource source;
	source.table = tableForTalker(talker);
	source.filterByTalker = false;
	return source;
}

static JParserFactoryItem<JParserV4> gs_parserV4Item(WeChatVersion::V4Version);
