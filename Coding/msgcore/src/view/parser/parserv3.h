#pragma once

#include <QHash>
#include <QSet>

#include "view/parser/databaseparser.h"

class JParserV3 final : public JDatabaseParser
{
public:
	explicit JParserV3(JSqliteConnection *connection);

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

private:
	bool loadMessageTalkers(QString *errorMessage);
	bool loadContactsTable(QString *errorMessage);
	void detectSelfUserName();
	JViewMessage decodeRow(const QSqlQuery &query, const QString &talker) const;
	QString decodePayload(const QVariant &content, const QVariant &compressed) const;

	QHash<QString, JViewConversation> m_conversationMap;
	QSet<QString> m_talkersWithMessages;
	std::int64_t m_totalMessages = -1;
};
