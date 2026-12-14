#include <gtest/gtest.h>

#include <QByteArray>
#include <QDir>
#include <QTemporaryDir>

#include "core_interface.h"
#include "view_interface.h"
#include "view_types.h"
#include "viewfixture.h"

static IJWeChatDBViewManager *ViewManager()
{
	IJCoreEntry *entry = GetCoreEntry();
	if (entry == nullptr)
		return nullptr;
	IJCoreApplication *application = entry->getCoreApplication();
	if (application == nullptr)
		return nullptr;
	return application->getViewManager();
}

static const JViewMessage *FindMessage(const QList<JViewMessage> &messages, std::int64_t localId)
{
	for (const JViewMessage &message : messages)
	{
		if (message.localId == localId)
			return &message;
	}
	return nullptr;
}

static const JViewConversation *FindConversation(const QList<JViewConversation> &conversations, const QString &talker)
{
	for (const JViewConversation &conversation : conversations)
	{
		if (conversation.talker == talker)
			return &conversation;
	}
	return nullptr;
}

static QList<JViewMessage> LoadAll(IJWeChatDBViewManager *manager, const QString &talker)
{
	QList<JViewMessage> messages;
	JViewMessageQuery query;
	query.limit = 50;
	query.older = true;
	JViewMessagePage page;
	QString errorMessage;
	EXPECT_TRUE(manager->loadMessages(talker, query, &messages, &page, &errorMessage)) << errorMessage.toStdString();
	return messages;
}

static const JViewGroupMember *FindMember(const QList<JViewGroupMember> &members, const QString &userName)
{
	for (const JViewGroupMember &member : members)
	{
		if (member.userName == userName)
			return &member;
	}
	return nullptr;
}

TEST(JViewParserTest, OpensV39Fixture)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	IJWeChatDBViewManager *manager = ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(info.version, WeChatVersion::V39Version);
	EXPECT_GT(info.tableCount, 3u);
	EXPECT_TRUE(info.hasSessions);
	QList<JViewConversation> conversations;
	ASSERT_TRUE(manager->getConversations(&conversations, &errorMessage)) << errorMessage.toStdString();
	ASSERT_GE(conversations.size(), 3);
	const JViewConversation *alice = FindConversation(conversations, QStringLiteral("alice"));
	ASSERT_NE(alice, nullptr);
	EXPECT_EQ(alice->unreadCount, 2);
	EXPECT_EQ(alice->messageCount, 6);
	EXPECT_FALSE(alice->name.isEmpty());
	EXPECT_NE(FindConversation(conversations, JViewFixture::GroupTalker()), nullptr);
	EXPECT_NE(FindConversation(conversations, QStringLiteral("dave")), nullptr);
	QList<JViewContact> contacts;
	ASSERT_TRUE(manager->getContacts(&contacts, &errorMessage)) << errorMessage.toStdString();
	EXPECT_FALSE(contacts.isEmpty());
	manager->closeDatabase();
}

TEST(JViewParserTest, ReadsV39Messages)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	IJWeChatDBViewManager *manager = ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	const QList<JViewMessage> messages = LoadAll(manager, QStringLiteral("alice"));
	ASSERT_EQ(messages.size(), 6);
	const JViewMessage *text = FindMessage(messages, 1);
	ASSERT_NE(text, nullptr);
	EXPECT_EQ(text->type, JMessageType::Text);
	EXPECT_EQ(text->content.text, QStringLiteral("hello world"));
	EXPECT_FALSE(text->isSelf);
	const JViewMessage *reply = FindMessage(messages, 2);
	ASSERT_NE(reply, nullptr);
	EXPECT_TRUE(reply->isSelf);
	const JViewMessage *image = FindMessage(messages, 3);
	ASSERT_NE(image, nullptr);
	EXPECT_EQ(image->type, JMessageType::Image);
	EXPECT_FALSE(image->content.unavailableReason.isEmpty());
	EXPECT_TRUE(image->content.placeholder);
	const JViewMessage *link = FindMessage(messages, 4);
	ASSERT_NE(link, nullptr);
	EXPECT_EQ(link->type, JMessageType::Link);
	EXPECT_EQ(link->content.title, QStringLiteral("Example Link"));
	const JViewMessage *quote = FindMessage(messages, 5);
	ASSERT_NE(quote, nullptr);
	EXPECT_EQ(quote->type, JMessageType::Quote);
	EXPECT_EQ(quote->content.quoteText, QStringLiteral("quoted body"));
	std::int32_t count = 0;
	ASSERT_TRUE(manager->countMessages(QStringLiteral("alice"), &count, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(count, 6);
	QList<JViewMessage> around;
	ASSERT_TRUE(manager->loadMessagesAround(QStringLiteral("alice"), image->createTime, image->localId, 1, &around, &errorMessage))
	    << errorMessage.toStdString();
	EXPECT_NE(FindMessage(around, image->localId), nullptr);
	manager->closeDatabase();
}

TEST(JViewParserTest, ReadsV39GroupAndSearch)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	IJWeChatDBViewManager *manager = ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	const QList<JViewMessage> groupMessages = LoadAll(manager, JViewFixture::GroupTalker());
	ASSERT_EQ(groupMessages.size(), 3);
	const JViewMessage *groupText = FindMessage(groupMessages, 6);
	ASSERT_NE(groupText, nullptr);
	EXPECT_EQ(groupText->senderUserName, QStringLiteral("bob"));
	EXPECT_FALSE(groupText->senderName.isEmpty());
	QList<JViewGroupMember> members;
	ASSERT_TRUE(manager->getGroupMembers(JViewFixture::GroupTalker(), &members, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(members.size(), 3);
	QList<JViewSearchHit> hits;
	ASSERT_TRUE(manager->searchMessages(QStringLiteral("hello"), QString(), 20, &hits, &errorMessage)) << errorMessage.toStdString();
	ASSERT_GE(hits.size(), 2);
	bool hasAlice = false;
	bool hasGroup = false;
	for (const JViewSearchHit &hit : hits)
	{
		if (hit.talker == QStringLiteral("alice"))
			hasAlice = true;
		if (hit.talker == JViewFixture::GroupTalker())
			hasGroup = true;
	}
	EXPECT_TRUE(hasAlice);
	EXPECT_TRUE(hasGroup);
	manager->closeDatabase();
}

TEST(JViewParserTest, OpensV4Fixture)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	IJWeChatDBViewManager *manager = ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(info.version, WeChatVersion::V4Version);
	EXPECT_EQ(info.messageTableCount, 2u);
	EXPECT_TRUE(info.hasAvatars);
	EXPECT_TRUE(info.hasGroupMembers);
	QList<JViewConversation> conversations;
	ASSERT_TRUE(manager->getConversations(&conversations, &errorMessage)) << errorMessage.toStdString();
	ASSERT_GE(conversations.size(), 3);
	const JViewConversation *alice = FindConversation(conversations, QStringLiteral("alice"));
	ASSERT_NE(alice, nullptr);
	EXPECT_EQ(alice->messageCount, 5);
	EXPECT_NE(FindConversation(conversations, JViewFixture::GroupTalker()), nullptr);
	EXPECT_NE(FindConversation(conversations, QStringLiteral("ghost")), nullptr);
	manager->closeDatabase();
}

TEST(JViewParserTest, ReadsV4Messages)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	IJWeChatDBViewManager *manager = ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	const QList<JViewMessage> messages = LoadAll(manager, QStringLiteral("alice"));
	ASSERT_EQ(messages.size(), 5);
	const JViewMessage *text = FindMessage(messages, 1);
	ASSERT_NE(text, nullptr);
	EXPECT_EQ(text->type, JMessageType::Text);
	EXPECT_EQ(text->content.text, QStringLiteral("hello v4"));
	EXPECT_FALSE(text->isSelf);
	const JViewMessage *reply = FindMessage(messages, 2);
	ASSERT_NE(reply, nullptr);
	EXPECT_TRUE(reply->isSelf);
	const JViewMessage *image = FindMessage(messages, 3);
	ASSERT_NE(image, nullptr);
	EXPECT_EQ(image->type, JMessageType::Image);
	EXPECT_FALSE(image->content.unavailableReason.isEmpty());
	EXPECT_TRUE(image->content.placeholder);
	const JViewMessage *link = FindMessage(messages, 4);
	ASSERT_NE(link, nullptr);
	EXPECT_EQ(link->type, JMessageType::Link);
	EXPECT_EQ(link->content.title, QStringLiteral("Example Link"));
	const JViewMessage *quote = FindMessage(messages, 5);
	ASSERT_NE(quote, nullptr);
	EXPECT_EQ(quote->type, JMessageType::Quote);
	EXPECT_EQ(quote->content.quoteText, QStringLiteral("quoted body"));
	QByteArray avatar;
	ASSERT_TRUE(manager->loadAvatar(QStringLiteral("alice"), &avatar, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(avatar.size(), 8);
	QList<JViewSearchHit> hits;
	ASSERT_TRUE(manager->searchMessages(QStringLiteral("hello v4"), QString(), 20, &hits, &errorMessage)) << errorMessage.toStdString();
	ASSERT_GE(hits.size(), 1);
	QList<JViewGroupMember> members;
	ASSERT_TRUE(manager->getGroupMembers(JViewFixture::GroupTalker(), &members, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(members.size(), 3);
	manager->closeDatabase();
}

TEST(JViewParserTest, ReadsV4GroupMembersFromRoomBuffer)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	IJWeChatDBViewManager *manager = ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewGroupMember> members;
	ASSERT_TRUE(manager->getGroupMembers(JViewFixture::GroupTalker(), &members, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(members.size(), 3);
	EXPECT_EQ(members.at(0).userName, QStringLiteral("carol"));
	EXPECT_EQ(members.at(1).userName, QStringLiteral("bob"));
	EXPECT_EQ(members.at(2).userName, QStringLiteral("alice"));
	EXPECT_EQ(FindMember(members, QStringLiteral("self")), nullptr);
	const JViewGroupMember *carol = FindMember(members, QStringLiteral("carol"));
	ASSERT_NE(carol, nullptr);
	EXPECT_EQ(carol->name, QStringLiteral("Carol G"));
	const JViewGroupMember *alice = FindMember(members, QStringLiteral("alice"));
	ASSERT_NE(alice, nullptr);
	EXPECT_EQ(alice->name, QStringLiteral("Alice G"));
	const JViewGroupMember *bob = FindMember(members, QStringLiteral("bob"));
	ASSERT_NE(bob, nullptr);
	EXPECT_EQ(bob->name, QStringLiteral("Bob"));
	manager->closeDatabase();
}

TEST(JViewParserTest, AlignsV39GroupDisplayNames)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	IJWeChatDBViewManager *manager = ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewGroupMember> members;
	ASSERT_TRUE(manager->getGroupMembers(JViewFixture::BlankSlotTalker(), &members, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(members.size(), 2);
	const JViewGroupMember *zed = FindMember(members, QStringLiteral("zed"));
	ASSERT_NE(zed, nullptr);
	EXPECT_EQ(zed->name, QStringLiteral("Zed"));
	manager->closeDatabase();
}
