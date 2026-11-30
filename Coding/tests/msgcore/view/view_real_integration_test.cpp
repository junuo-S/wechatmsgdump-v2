#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QString>

#include "core_interface.h"
#include "view_interface.h"

TEST(ViewIntegrationTest, ReadsRealDatabase)
{
	if (!QFile::exists(QDir::currentPath() + QStringLiteral("/run_viewer_integration.flag")))
		GTEST_SKIP() << "需要 run_viewer_integration.flag";
	const QString path = qEnvironmentVariable("WECHATMSGDUMP_VIEW_DB");
	if (path.isEmpty())
		GTEST_SKIP() << "需要 WECHATMSGDUMP_VIEW_DB";
	ComPtr<IJCoreEntry> entry(GetCoreEntry());
	ASSERT_NE(entry, nullptr);
	const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
	ASSERT_NE(application, nullptr);
	ComPtr<IJWeChatDBViewManager> manager(application->getViewManager());
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	EXPECT_FALSE(info.versionLabel.isEmpty());
	EXPECT_GT(info.tableCount, 10u);
	QList<JViewConversation> conversations;
	ASSERT_TRUE(manager->getConversations(&conversations, &errorMessage)) << errorMessage.toStdString();
	EXPECT_FALSE(conversations.isEmpty());
	QList<JViewContact> contacts;
	ASSERT_TRUE(manager->getContacts(&contacts, &errorMessage)) << errorMessage.toStdString();
	EXPECT_FALSE(contacts.isEmpty());
	JViewStats stats;
	ASSERT_TRUE(manager->loadStats(&stats, &errorMessage)) << errorMessage.toStdString();
	EXPECT_GT(stats.totalMessages, 0);
	EXPECT_GT(stats.conversations, 0u);
	std::uint32_t loadedMessages = 0;
	std::uint32_t inspected = 0;
	for (const JViewConversation &conversation : conversations)
	{
		if (inspected >= 50 || loadedMessages > 0)
			break;
		JViewMessageQuery query;
		QList<JViewMessage> messages;
		JViewMessagePage page;
		if (!manager->loadMessages(conversation.talker, query, &messages, &page, &errorMessage))
			continue;
		++inspected;
		loadedMessages += static_cast<std::uint32_t>(messages.size());
	}
	EXPECT_GT(inspected, 0u);
	EXPECT_GT(loadedMessages, 0u);
	manager->closeDatabase();
	EXPECT_FALSE(manager->isOpen());
}
