#pragma once

#include <QHash>
#include <QList>
#include <QSet>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>

#include "view/parser/databaseparser.h"

class JParserV4 final : public JDatabaseParser
{
public:
	explicit JParserV4(JSqliteConnection *connection);

	WeChatVersion version() const override;
	bool initialize(QString *errorMessage) override;
	bool loadConversations(QList<JViewConversation> *conversations, QString *errorMessage) override;
	bool loadMessages(const QString &talker, const JViewMessageQuery &query, QList<JViewMessage> *messages,
		JViewMessagePage *page, QString *errorMessage) override;
	bool loadMessagesAround(const QString &talker, std::int64_t createTime, std::int64_t localId,
		std::uint32_t radius, QList<JViewMessage> *messages, QString *errorMessage) override;
	bool countMessages(const QString &talker, std::int32_t *count, QString *errorMessage) override;
	bool searchMessages(const QString &keyword, const QString &talker, std::uint32_t limit, QList<JViewSearchHit> *hits, QString *errorMessage) override;
	bool loadGroupMembers(const QString &room, QList<JViewGroupMember> *members, QString *errorMessage) override;
	bool loadAvatar(const QString &userName, QByteArray *image, QString *errorMessage) override;
	bool totalMessages(std::int64_t *total, QString *errorMessage) override;
	std::uint32_t orphanMessageTables() const override;
	JAnalyticsSource analyticsSource(const QString &talker) const override;

	static QString tableNameForTalker(const QString &talker);

private:
	bool loadContactsTable(QString *errorMessage);
	bool loadNameToId(QString *errorMessage);
	bool appendMembersFromRoomBuffer(const QString &room, QList<JViewGroupMember> *members);
	bool appendMembersFromMemberTable(const QString &room, QList<JViewGroupMember> *members);
	bool appendMembersFromIdIndex(const QString &room, QList<JViewGroupMember> *members, QString *errorMessage);
	bool loadSenderNames(QString *errorMessage);
	bool loadSenderNamesFromTable(QString *errorMessage);
	void loadSenderNamesFromShards();
	void loadShardSenders(const JSqliteConnection &shard);
	void detectSelfUserName();
	void detectSelfBySenders();
	bool buildTableMap(QString *errorMessage);
	QString tableForTalker(const QString &talker) const;
	QString talkerForTable(const QString &table) const;
	QString senderFor(const QString &table, std::int64_t createTime, std::int64_t senderId) const;
	JViewMessage decodeRow(const QSqlQuery &query, const QString &talker) const;
	QString decodePayload(const QVariant &content, const QVariant &compressed, int compressionType) const;

	struct JSenderRange
	{
		std::int64_t fromTime = 0;
		std::int64_t toTime = 0;
		QHash<std::int64_t, QString> names;
	};

	QHash<std::int64_t, QString> m_idToUserName;
	QHash<QString, QHash<std::int64_t, QString>> m_senderNames;
	QHash<QString, QList<JSenderRange>> m_senderRanges;
	QSet<QString> m_shardTables;
	QHash<QString, QString> m_talkerToTable;
	QHash<QString, QString> m_tableToTalker;
	QHash<QString, JViewConversation> m_conversationMap;
	QSet<QString> m_allMessageTables;
	std::uint32_t m_orphanTables = 0;
	std::int64_t m_totalMessages = -1;
};
