#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include "core_interface.h"
#include "view_types.h"

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a06")) IJWeChatDBViewManager : public IJUnknown
{
	virtual bool locateDatabase(const QString &wxidHint, const QString &resultPathHint, JViewLocation *location) = 0;
	virtual bool openDatabase(const QString &path, JViewDatabaseInfo *info, QString *errorMessage) = 0;
	virtual void closeDatabase() = 0;
	virtual bool isOpen() = 0;
	virtual bool getConversations(QList<JViewConversation> *items, QString *errorMessage) = 0;
	virtual bool getContacts(QList<JViewContact> *items, QString *errorMessage) = 0;
	virtual bool getGroupMembers(const QString &room, QList<JViewGroupMember> *items, QString *errorMessage) = 0;
	virtual bool loadMessages(const QString &talker, const JViewMessageQuery &query, QList<JViewMessage> *items,
		JViewMessagePage *page, QString *errorMessage) = 0;
	virtual bool loadMessagesAround(const QString &talker, std::int64_t createTime, std::int64_t localId,
		std::int32_t radius, QList<JViewMessage> *items, QString *errorMessage) = 0;
	virtual bool countMessages(const QString &talker, std::int32_t *count, QString *errorMessage) = 0;
	virtual bool searchMessages(const QString &keyword, const QString &talker, std::int32_t limit, QList<JViewSearchHit> *items, QString *errorMessage) = 0;
	virtual bool loadStats(JViewStats *stats, QString *errorMessage) = 0;
	virtual bool buildAnalytics(const JViewAnalyticsRequest &request, const QList<JViewConversation> &conversations,
		JViewAnalyticsReport *report, QString *errorMessage) = 0;
	virtual bool loadAvatar(const QString &userName, QByteArray *imageBytes, QString *errorMessage) = 0;
	virtual QString getSelfUserName() = 0;
	virtual void cancel() = 0;
	virtual void shutdown() = 0;
};
