#include "view/parser/parserv3.h"

#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <algorithm>

#include "junuobase/qt.h"

#include "view/codec/payloaddecoder.h"
#include "view/common/contactclassifier.h"
#include "view/common/messageclassifier.h"
#include "view/common/previewbuilder.h"
#include "view/parser/parserfactory.h"

static const char *kMessageColumns = "localId, MsgSvrID, CreateTime, Type, SubType, IsSender, StrContent, CompressContent, BytesExtra";

struct JSessionRow
{
	QString nickName;
	QString preview;
	std::int32_t unreadCount = 0;
	std::int64_t lastTime = 0;
};

struct JAggregateRow
{
	std::int64_t count = 0;
	std::int64_t lastTime = 0;
};

JParserV3::JParserV3(JSqliteConnection *connection)
	: JDatabaseParser(connection)
{
}

WeChatVersion JParserV3::version() const
{
	return WeChatVersion::V39Version;
}

bool JParserV3::initialize(QString *errorMessage)
{
	if (!loadMessageTalkers(errorMessage))
		return false;
	if (!loadContactsTable(errorMessage))
		return false;
	detectSelfUserName();
	if (isCancelled())
		return false;
	m_totalMessages = -1;
	return true;
}

bool JParserV3::loadMessageTalkers(QString *errorMessage)
{
	m_talkersWithMessages.clear();
	bool hasMessageTable = false;
	if (!connection().hasTable(QStringLiteral("MSG"), &hasMessageTable, errorMessage))
		return false;
	if (!hasMessageTable)
		return true;
	QSqlQuery query(connection().database());
	if (!query.exec(QStringLiteral("SELECT DISTINCT StrTalker FROM MSG")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取会话索引失败");
		return false;
	}
	while (query.next())
	{
		if (isCancelled())
			return false;
		const QString talker = query.value(0).toString();
		if (!talker.isEmpty())
			m_talkersWithMessages.insert(talker);
	}
	return true;
}

bool JParserV3::loadContactsTable(QString *errorMessage)
{
	QHash<QString, JViewContact> contacts;
	bool hasContactTable = false;
	if (!connection().hasTable(QStringLiteral("Contact"), &hasContactTable, errorMessage))
		return false;
	if (hasContactTable)
	{
		QSqlQuery query(connection().database());
		const bool classified = query.exec(QStringLiteral("SELECT UserName, Alias, Remark, NickName, Type, VerifyFlag FROM Contact"));
		if (!classified && !query.exec(QStringLiteral("SELECT UserName, Alias, Remark, NickName FROM Contact")))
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
			contact.userName = query.value(0).toString();
			if (contact.userName.isEmpty())
				continue;
			contact.alias = query.value(1).toString();
			contact.remark = query.value(2).toString();
			contact.name = query.value(3).toString();
			const std::int32_t type = classified ? query.value(4).toInt() : 0;
			const std::int32_t verifyFlag = classified ? query.value(5).toInt() : 0;
			contact.category = JContactClassifier::classifyV39(contact.userName, type, verifyFlag,
			    !contact.remark.isEmpty());
			contact.hasChatHistory = m_talkersWithMessages.contains(contact.userName);
			contacts.insert(contact.userName, contact);
		}
	}
	if (isCancelled())
		return false;
	setContacts(contacts);
	return true;
}

void JParserV3::detectSelfUserName()
{
	QSqlQuery query(connection().database());
	if (!query.exec(QStringLiteral("SELECT BytesExtra FROM MSG WHERE BytesExtra IS NOT NULL LIMIT 2000")))
		return;
	while (query.next())
	{
		const QByteArray bytes = query.value(0).toByteArray();
		if (bytes.isEmpty())
			continue;
		junuo::qt::codec::ProtoBytes extra;
		extra.parse(bytes);
		const int fields[] = {3, 4, 18};
		for (const int field : fields)
		{
			const QString value = extra.value(field);
			if (!value.startsWith(QStringLiteral("wxid_")))
				continue;
			QString candidate = value;
			int cut = -1;
			for (int index = 0; index < candidate.size(); ++index)
			{
				const QChar character = candidate.at(index);
				if (character == QLatin1Char('\\') || character == QLatin1Char('/'))
				{
					cut = index;
					break;
				}
			}
			if (cut > 0)
				candidate = candidate.left(cut);
			setSelfUserName(candidate);
			return;
		}
	}
}

QString JParserV3::decodePayload(const QVariant &content, const QVariant &compressed) const
{
	QString errorMessage;
	return JPayloadDecoder::decodeV3(content.toString(), compressed.toByteArray(), &errorMessage);
}

JViewMessage JParserV3::decodeRow(const QSqlQuery &query, const QString &talker) const
{
	const std::int64_t localId = query.value(0).toLongLong();
	const std::int64_t serverId = query.value(1).toLongLong();
	const std::int64_t createTime = query.value(2).toLongLong();
	const std::uint32_t rawType = query.value(3).toUInt();
	const std::uint32_t subType = query.value(4).toUInt();
	const bool isSelf = query.value(5).toInt() != 0;
	const QString payload = decodePayload(query.value(6), query.value(7));
	QString sender;
	if (!isSelf && JMessageClassifier::isGroupTalker(talker))
	{
		junuo::qt::codec::ProtoBytes extra;
		extra.parse(query.value(8).toByteArray());
		sender = extra.value(1);
	}
	return makeMessage(rawType, subType, payload, talker, sender, isSelf, createTime, localId, serverId);
}

bool JParserV3::loadConversations(QList<JViewConversation> *conversations, QString *errorMessage)
{
	if (conversations == nullptr)
		return false;
	QHash<QString, JAggregateRow> aggregates;
	QSqlQuery aggregateQuery(connection().database());
	if (!aggregateQuery.exec(QStringLiteral("SELECT StrTalker, COUNT(*), MAX(CreateTime) FROM MSG GROUP BY StrTalker")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取会话列表失败：") + aggregateQuery.lastError().text();
		return false;
	}
	while (aggregateQuery.next())
	{
		if (isCancelled())
			return false;
		const QString talker = aggregateQuery.value(0).toString();
		JAggregateRow row;
		row.count = aggregateQuery.value(1).toLongLong();
		row.lastTime = aggregateQuery.value(2).toLongLong();
		aggregates.insert(talker, row);
	}
	QHash<QString, JViewMessage> lastMessages;
	QSqlQuery lastQuery(connection().database());
	const QString lastSql = QStringLiteral("SELECT StrTalker, %1 FROM (SELECT StrTalker, Type, SubType, StrContent, "
		"CompressContent, ROW_NUMBER() OVER (PARTITION BY StrTalker ORDER BY CreateTime DESC, localId DESC) AS rn FROM MSG) "
		"WHERE rn = 1").arg(QLatin1String("Type, SubType, StrContent, CompressContent"));
	if (lastQuery.exec(lastSql))
	{
		while (lastQuery.next())
		{
			if (isCancelled())
				return false;
			const QString talker = lastQuery.value(0).toString();
			const QString payload = decodePayload(lastQuery.value(3), lastQuery.value(4));
			lastMessages.insert(talker, makeMessage(lastQuery.value(1).toUInt(), lastQuery.value(2).toUInt(), payload, talker, QString(), false, 0, 0, 0));
		}
	}
	if (isCancelled())
		return false;
	QHash<QString, JSessionRow> sessions;
	bool hasSessionTable = false;
	if (!connection().hasTable(QStringLiteral("Session"), &hasSessionTable, errorMessage))
		return false;
	if (hasSessionTable)
	{
		QSqlQuery sessionQuery(connection().database());
		if (!sessionQuery.exec(QStringLiteral("SELECT strUsrName, strNickName, nUnReadCount, nTime, strContent FROM Session")))
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("读取会话列表失败：") + sessionQuery.lastError().text();
			return false;
		}
		while (sessionQuery.next())
		{
			if (isCancelled())
				return false;
			const QString talker = sessionQuery.value(0).toString();
			if (talker.isEmpty())
				continue;
			JSessionRow row;
			row.nickName = sessionQuery.value(1).toString();
			row.unreadCount = sessionQuery.value(2).toInt();
			row.lastTime = sessionQuery.value(3).toLongLong();
			row.preview = sessionQuery.value(4).toString();
			sessions.insert(talker, row);
		}
	}
	if (isCancelled())
		return false;
	QSet<QString> talkers;
	for (auto it = aggregates.cbegin(); it != aggregates.cend(); ++it)
		talkers.insert(it.key());
	for (auto it = sessions.cbegin(); it != sessions.cend(); ++it)
		talkers.insert(it.key());
	QList<JViewConversation> result;
	result.reserve(talkers.size());
	for (const QString &talker : talkers)
	{
		if (isCancelled())
			return false;
		const JSessionRow session = sessions.value(talker);
		JViewConversation conversation;
		conversation.talker = talker;
		conversation.type = JMessageClassifier::conversationType(talker);
		conversation.name = displayName(talker, session.nickName);
		conversation.unreadCount = session.unreadCount;
		const JAggregateRow aggregate = aggregates.value(talker);
		conversation.lastTime = std::max<std::int64_t>(aggregate.lastTime, session.lastTime);
		conversation.messageCount = static_cast<std::int32_t>(aggregate.count);
		const auto lastIt = lastMessages.constFind(talker);
		if (lastIt != lastMessages.cend())
			conversation.preview = JPreviewBuilder::build(lastIt.value());
		else if (!session.preview.isEmpty())
			conversation.preview = junuo::qt::text::Truncate(session.preview, 120);
		result.push_back(conversation);
	}
	std::sort(result.begin(), result.end(), [&aggregates](const JViewConversation &left, const JViewConversation &right) {
		const bool leftHasMessages = aggregates.value(left.talker).count > 0;
		const bool rightHasMessages = aggregates.value(right.talker).count > 0;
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

bool JParserV3::loadMessages(const QString &talker, const JViewMessageQuery &query, QList<JViewMessage> *messages,
	JViewMessagePage *page, QString *errorMessage)
{
	if (messages == nullptr || page == nullptr)
		return false;
	*messages = QList<JViewMessage>();
	*page = JViewMessagePage();
	if (talker.isEmpty())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("会话标识为空");
		return false;
	}
	if (query.limit > JViewLimits::MaxMessagePageSize)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("请求数量超过上限");
		return false;
	}
	const std::uint32_t limit = query.limit == 0 ? JViewLimits::DefaultMessagePageSize : query.limit;
	QString sql = QStringLiteral("SELECT %1 FROM MSG WHERE StrTalker = ?").arg(QLatin1String(kMessageColumns));
	QSqlQuery sqlQuery(connection().database());
	if (query.beforeTime > 0 || query.beforeLocalId > 0)
	{
		sql += QStringLiteral(" AND (CreateTime < ? OR (CreateTime = ? AND localId < ?))");
		sql += QStringLiteral(" ORDER BY CreateTime DESC, localId DESC LIMIT ?");
		if (!sqlQuery.prepare(sql))
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("读取消息失败");
			return false;
		}
		sqlQuery.addBindValue(talker);
		sqlQuery.addBindValue(query.beforeTime);
		sqlQuery.addBindValue(query.beforeTime);
		sqlQuery.addBindValue(query.beforeLocalId);
		sqlQuery.addBindValue(static_cast<int>(limit) + 1);
	}
	else
	{
		sql += QStringLiteral(" ORDER BY CreateTime DESC, localId DESC LIMIT ?");
		if (!sqlQuery.prepare(sql))
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("读取消息失败");
			return false;
		}
		sqlQuery.addBindValue(talker);
		sqlQuery.addBindValue(static_cast<int>(limit) + 1);
	}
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

bool JParserV3::loadMessagesAround(const QString &talker, std::int64_t createTime, std::int64_t localId,
	std::uint32_t radius, QList<JViewMessage> *messages, QString *errorMessage)
{
	if (messages == nullptr)
		return false;
	*messages = QList<JViewMessage>();
	if (talker.isEmpty())
		return false;
	if (radius > JViewLimits::MaxAroundRadius)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("请求数量超过上限");
		return false;
	}
	const std::uint32_t limit = radius == 0 ? JViewLimits::DefaultAroundRadius : radius;
	const QString columns = QLatin1String(kMessageColumns);
	QSqlQuery beforeQuery(connection().database());
	const QString beforeSql = QStringLiteral("SELECT %1 FROM MSG WHERE StrTalker = ? AND (CreateTime < ? OR "
		"(CreateTime = ? AND localId < ?)) ORDER BY CreateTime DESC, localId DESC LIMIT ?").arg(columns);
	if (!beforeQuery.prepare(beforeSql))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	beforeQuery.addBindValue(talker);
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
	const QString targetSql = QStringLiteral("SELECT %1 FROM MSG WHERE StrTalker = ? AND CreateTime = ? AND localId = ? LIMIT 1").arg(columns);
	if (targetQuery.prepare(targetSql))
	{
		targetQuery.addBindValue(talker);
		targetQuery.addBindValue(createTime);
		targetQuery.addBindValue(localId);
		if (targetQuery.exec() && targetQuery.next())
			result.push_back(decodeRow(targetQuery, talker));
	}
	if (isCancelled())
		return false;
	QSqlQuery afterQuery(connection().database());
	const QString afterSql = QStringLiteral("SELECT %1 FROM MSG WHERE StrTalker = ? AND (CreateTime > ? OR "
		"(CreateTime = ? AND localId > ?)) ORDER BY CreateTime ASC, localId ASC LIMIT ?").arg(columns);
	if (!afterQuery.prepare(afterSql))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取消息失败");
		return false;
	}
	afterQuery.addBindValue(talker);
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

bool JParserV3::countMessages(const QString &talker, std::int32_t *count, QString *errorMessage)
{
	if (count == nullptr)
		return false;
	*count = 0;
	QSqlQuery query(connection().database());
	if (!query.prepare(QStringLiteral("SELECT COUNT(*) FROM MSG WHERE StrTalker = ?")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("统计消息数量失败");
		return false;
	}
	query.addBindValue(talker);
	if (!query.exec() || !query.next())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("统计消息数量失败");
		return false;
	}
	*count = query.value(0).toInt();
	return true;
}

bool JParserV3::searchMessages(const QString &keyword, const QString &talker, std::uint32_t limit, QList<JViewSearchHit> *hits, QString *errorMessage)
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
	QString sql = QStringLiteral("SELECT StrTalker, localId, CreateTime, Type, SubType, StrContent, CompressContent "
		"FROM MSG WHERE (StrContent LIKE ? ESCAPE '\\' OR (CompressContent IS NOT NULL AND length(CompressContent) > 0))");
	if (!talker.isEmpty())
		sql += QStringLiteral(" AND StrTalker = ?");
	sql += QStringLiteral(" ORDER BY CreateTime DESC, localId DESC");
	QSqlQuery query(connection().database());
	if (!query.prepare(sql))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("搜索消息失败");
		return false;
	}
	query.addBindValue(pattern);
	if (!talker.isEmpty())
		query.addBindValue(talker);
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
		const QString hitTalker = query.value(0).toString();
		const QString payload = decodePayload(query.value(5), query.value(6));
		if (!payload.contains(keyword, Qt::CaseInsensitive))
			continue;
		const JViewMessage message = makeMessage(query.value(3).toUInt(), query.value(4).toUInt(), payload, hitTalker,
			QString(), false, query.value(2).toLongLong(), query.value(1).toLongLong(), 0);
		JViewSearchHit hit;
		hit.talker = hitTalker;
		hit.conversationName = displayName(hitTalker);
		hit.preview = JPreviewBuilder::build(message);
		hit.createTime = message.createTime;
		hit.localId = message.localId;
		hit.rawType = message.rawType;
		hit.rawSubType = message.rawSubType;
		hits->push_back(hit);
		if (hits->size() >= static_cast<int>(capped))
			break;
	}
	if (isCancelled())
		return false;
	return true;
}

bool JParserV3::loadGroupMembers(const QString &room, QList<JViewGroupMember> *members, QString *errorMessage)
{
	if (members == nullptr)
		return false;
	*members = QList<JViewGroupMember>();
	bool hasChatRoomTable = false;
	if (!connection().hasTable(QStringLiteral("ChatRoom"), &hasChatRoomTable, errorMessage))
		return false;
	if (!hasChatRoomTable)
		return true;
	QSqlQuery query(connection().database());
	if (!query.prepare(QStringLiteral("SELECT UserNameList, DisplayNameList FROM ChatRoom WHERE ChatRoomName = ?")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取群成员失败");
		return false;
	}
	query.addBindValue(room);
	if (!query.exec() || !query.next())
		return true;
	const QStringList userNames = query.value(0).toString().split(QChar(0x07), Qt::KeepEmptyParts);
	const QStringList displayNames = query.value(1).toString().split(QChar(0x07), Qt::KeepEmptyParts);
	QSet<QString> seen;
	for (int index = 0; index < userNames.size(); ++index)
	{
		if (isCancelled())
			return false;
		const QString userName = userNames.at(index).trimmed();
		if (userName.isEmpty() || seen.contains(userName))
			continue;
		seen.insert(userName);
		JViewGroupMember member;
		member.userName = userName;
		member.name = displayName(userName, displayNames.value(index));
		member.hasChatHistory = m_talkersWithMessages.contains(userName);
		members->push_back(member);
	}
	if (isCancelled())
		return false;
	return true;
}

bool JParserV3::loadAvatar(const QString &userName, QByteArray *image, QString *errorMessage)
{
	(void)userName;
	(void)errorMessage;
	if (image != nullptr)
		image->clear();
	return false;
}

bool JParserV3::totalMessages(std::int64_t *total, QString *errorMessage)
{
	if (total == nullptr)
		return false;
	if (m_totalMessages >= 0)
	{
		*total = m_totalMessages;
		return true;
	}
	QSqlQuery query(connection().database());
	if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM MSG")) || !query.next())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("统计消息数量失败");
		return false;
	}
	if (isCancelled())
		return false;
	m_totalMessages = query.value(0).toLongLong();
	*total = m_totalMessages;
	return true;
}

std::uint32_t JParserV3::orphanMessageTables() const
{
	return 0;
}

JAnalyticsSource JParserV3::analyticsSource(const QString &talker) const
{
	Q_UNUSED(talker);
	JAnalyticsSource source;
	source.table = QStringLiteral("MSG");
	source.filterByTalker = true;
	return source;
}

static JParserFactoryItem<JParserV3> gs_parserV3Item(WeChatVersion::V39Version);
