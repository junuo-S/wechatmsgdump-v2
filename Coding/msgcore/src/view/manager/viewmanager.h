#pragma once

#include <atomic>
#include <memory>
#include <mutex>

#include "base/com_base.h"
#include "core_interface.h"
#include "view/service/viewdataset.h"

class JWeChatDBViewManager : public IJWeChatDBViewManager
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJWeChatDBViewManager)
	END_INTERFACE_MAP()

	JWeChatDBViewManager();
	~JWeChatDBViewManager();

	bool locateDatabase(const QString &wxidHint, const QString &resultPathHint, JViewLocation *location) override;
	bool openDatabase(const QString &path, JViewDatabaseInfo *info, QString *errorMessage) override;
	void closeDatabase() override;
	bool isOpen() override;
	bool getConversations(QList<JViewConversation> *items, QString *errorMessage) override;
	bool getContacts(QList<JViewContact> *items, QString *errorMessage) override;
	bool getGroupMembers(const QString &room, QList<JViewGroupMember> *items, QString *errorMessage) override;
	bool loadMessages(const QString &talker, const JViewMessageQuery &query, QList<JViewMessage> *items,
		JViewMessagePage *page, QString *errorMessage) override;
	bool loadMessagesAround(const QString &talker, std::int64_t createTime, std::int64_t localId,
		std::int32_t radius, QList<JViewMessage> *items, QString *errorMessage) override;
	bool countMessages(const QString &talker, std::int32_t *count, QString *errorMessage) override;
	bool searchMessages(const QString &keyword, const QString &talker, std::int32_t limit, QList<JViewSearchHit> *items, QString *errorMessage) override;
	bool loadStats(JViewStats *stats, QString *errorMessage) override;
	bool buildAnalytics(const JViewAnalyticsRequest &request, const QList<JViewConversation> &conversations,
		JViewAnalyticsReport *report, QString *errorMessage) override;
	bool loadAvatar(const QString &userName, QByteArray *imageBytes, QString *errorMessage) override;
	QString getSelfUserName() override;
	void cancel() override;
	void shutdown() override;

private:
	JDatabaseParser *parser() const;
	bool conversationsCached(JDatabaseParser *databaseParser, QList<JViewConversation> *items, QString *errorMessage);

	std::mutex m_mutex;
	std::atomic<bool> m_shutdownRequested{false};
	std::unique_ptr<JViewDataset> m_dataset;
	QList<JViewConversation> m_conversations;
	bool m_conversationsLoaded = false;
};
