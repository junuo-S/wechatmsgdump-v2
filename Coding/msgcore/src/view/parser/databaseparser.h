#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

#include <atomic>
#include <cstdint>

#include "view_types.h"
#include "view/analytics/analyticsschema.h"
#include "view/database/sqliteconnection.h"
#include "view/service/namedirectory.h"

class JAnalyticsBuilder;

class JDatabaseParser
{
public:
	JDatabaseParser(const JDatabaseParser &) = delete;
	JDatabaseParser &operator=(const JDatabaseParser &) = delete;
	virtual ~JDatabaseParser();

	virtual WeChatVersion version() const = 0;
	virtual bool initialize(QString *errorMessage) = 0;
	virtual bool loadConversations(QList<JViewConversation> *conversations, QString *errorMessage) = 0;
	virtual bool loadMessages(const QString &talker, const JViewMessageQuery &query, QList<JViewMessage> *messages,
		JViewMessagePage *page, QString *errorMessage) = 0;
	virtual bool loadMessagesAround(const QString &talker, std::int64_t createTime, std::int64_t localId,
		std::uint32_t radius, QList<JViewMessage> *messages, QString *errorMessage) = 0;
	virtual bool countMessages(const QString &talker, std::int32_t *count, QString *errorMessage) = 0;
	virtual bool searchMessages(const QString &keyword, const QString &talker, std::uint32_t limit, QList<JViewSearchHit> *hits, QString *errorMessage) = 0;
	virtual bool loadGroupMembers(const QString &room, QList<JViewGroupMember> *members, QString *errorMessage) = 0;
	virtual bool loadAvatar(const QString &userName, QByteArray *image, QString *errorMessage) = 0;
	virtual bool totalMessages(std::int64_t *total, QString *errorMessage) = 0;
	virtual std::uint32_t orphanMessageTables() const = 0;
	/// 会话对应的消息来源：3.9 全部落在 MSG 表并需按 StrTalker 过滤，4.x 每会话一张 Msg_ 表。
	virtual JAnalyticsSource analyticsSource(const QString &talker) const = 0;
	/// 聚合统计：遍历消息来源并把结果交给 JAnalyticsBuilder。
	bool buildAnalytics(const JViewAnalyticsRequest &request, const QList<JViewConversation> &conversations,
		JViewAnalyticsReport *report, QString *errorMessage);

	QString displayName(const QString &userName, const QString &fallback = QString()) const;
	const QHash<QString, JViewContact> &contactMap() const;
	QString selfUserName() const;
	void cancel();
	void resetCancel();
	bool isCancelled() const;

protected:
	explicit JDatabaseParser(JSqliteConnection *connection);
	JSqliteConnection &connection();
	JNameDirectory &names();
	void setContacts(const QHash<QString, JViewContact> &contacts);
	void setSelfUserName(const QString &userName);
	JViewMessage makeMessage(std::uint32_t rawType, std::uint32_t rawSubType, const QString &payload,
		const QString &talker, const QString &senderUserName, bool isSelf, std::int64_t createTime, std::int64_t localId,
		std::int64_t serverId) const;

private:
	friend class JAnalyticsBuilder;

	JSqliteConnection *m_connection = nullptr;
	JNameDirectory m_names;
	QString m_selfUserName;
	std::atomic<bool> m_cancelled{false};
};
