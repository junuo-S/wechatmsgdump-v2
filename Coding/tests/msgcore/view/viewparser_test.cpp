#include <gtest/gtest.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>

#include "core_interface.h"
#include "core_types.h"
#include "viewfixture.h"
#include "../support/coreaccess.h"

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

static QList<JViewMessage> LoadAll(const ComPtr<IJWeChatDBViewManager> &manager, const QString &talker)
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

static const JViewContact *FindContact(const QList<JViewContact> &contacts, const QString &userName)
{
	for (const JViewContact &contact : contacts)
	{
		if (contact.userName == userName)
			return &contact;
	}
	return nullptr;
}

TEST(JViewParserTest, OpensV39Fixture)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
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
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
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
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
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

TEST(JViewParserTest, SearchesCompressedV39Content)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const QString connectionName = QStringLiteral("wmd_viewparser_compressed_v39");
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(path);
		ASSERT_TRUE(database.open());
		QSqlQuery message(database);
		message.prepare(QStringLiteral("UPDATE MSG SET StrContent = ?, CompressContent = ? WHERE localId = 1"));
		message.addBindValue(QString());
		message.addBindValue(JViewFixture::Lz4Compress(QByteArrayLiteral("compressed needle v39")));
		ASSERT_TRUE(message.exec()) << message.lastError().text().toStdString();
		database.close();
	}
	QSqlDatabase::removeDatabase(connectionName);
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewSearchHit> hits;
	ASSERT_TRUE(manager->searchMessages(QStringLiteral("needle v39"), QString(), 20, &hits, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(hits.size(), 1);
	EXPECT_EQ(hits.first().talker, QStringLiteral("alice"));
	EXPECT_EQ(hits.first().localId, 1);
	manager->closeDatabase();
}

TEST(JViewParserTest, OpensV4Fixture)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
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
	EXPECT_EQ(alice->preview, QStringLiteral("hello v4 [Blush]"));
	ASSERT_EQ(alice->previewSegments.size(), 2);
	EXPECT_FALSE(alice->previewSegments.at(0).isEmoji());
	EXPECT_EQ(alice->previewSegments.at(0).text, QStringLiteral("hello v4 "));
	EXPECT_TRUE(alice->previewSegments.at(1).isEmoji());
	EXPECT_EQ(alice->previewSegments.at(1).text, QStringLiteral("[Blush]"));
	EXPECT_FALSE(alice->previewSegments.at(1).id.isEmpty());
	EXPECT_TRUE(alice->previewSegments.at(1).asset.startsWith(QStringLiteral("qrc:/emoji/")));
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
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	const QList<JViewMessage> messages = LoadAll(manager, QStringLiteral("alice"));
	ASSERT_EQ(messages.size(), 5);
	const JViewMessage *text = FindMessage(messages, 1);
	ASSERT_NE(text, nullptr);
	EXPECT_EQ(text->type, JMessageType::Text);
	EXPECT_EQ(text->content.text, QStringLiteral("hello v4 [Blush] [微笑]"));
	ASSERT_EQ(text->content.textSegments.size(), 4);
	EXPECT_EQ(text->content.textSegments.at(0).text, QStringLiteral("hello v4 "));
	EXPECT_FALSE(text->content.textSegments.at(0).isEmoji());
	EXPECT_TRUE(text->content.textSegments.at(1).isEmoji());
	EXPECT_EQ(text->content.textSegments.at(1).text, QStringLiteral("[Blush]"));
	EXPECT_FALSE(text->content.textSegments.at(1).id.isEmpty());
	EXPECT_EQ(text->content.textSegments.at(2).text, QStringLiteral(" "));
	EXPECT_TRUE(text->content.textSegments.at(3).isEmoji());
	EXPECT_EQ(text->content.textSegments.at(3).text, QStringLiteral("[微笑]"));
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

TEST(JViewParserTest, SearchesCompressedV4Content)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const QString table = QStringLiteral("Msg_") + QString::fromLatin1(QCryptographicHash::hash(QByteArrayLiteral("alice"), QCryptographicHash::Md5).toHex());
	const QString connectionName = QStringLiteral("wmd_viewparser_compressed_v4");
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(path);
		ASSERT_TRUE(database.open());
		QSqlQuery message(database);
		message.prepare(QStringLiteral("UPDATE %1 SET message_content = ?, WCDB_CT_message_content = 4 WHERE local_id = 1").arg(table));
		message.addBindValue(JViewFixture::ZstdCompress(QByteArrayLiteral("compressed needle v4")));
		ASSERT_TRUE(message.exec()) << message.lastError().text().toStdString();
		message.prepare(QStringLiteral("UPDATE %1 SET message_content = ?, compress_content = ?, WCDB_CT_message_content = 4 WHERE local_id = 2").arg(table));
		message.addBindValue(QVariant());
		message.addBindValue(JViewFixture::ZstdCompress(QByteArrayLiteral("compressed needle backup")));
		ASSERT_TRUE(message.exec()) << message.lastError().text().toStdString();
		database.close();
	}
	QSqlDatabase::removeDatabase(connectionName);
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewSearchHit> hits;
	ASSERT_TRUE(manager->searchMessages(QStringLiteral("needle v4"), QString(), 20, &hits, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(hits.size(), 1);
	EXPECT_EQ(hits.first().talker, QStringLiteral("alice"));
	EXPECT_EQ(hits.first().localId, 1);
	ASSERT_TRUE(manager->searchMessages(QStringLiteral("needle backup"), QString(), 20, &hits, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(hits.size(), 1);
	EXPECT_EQ(hits.first().localId, 2);
	manager->closeDatabase();
}

TEST(JViewParserTest, SortsV4SearchHitsGloballyAndAppliesLimit)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewSearchHit> hits;
	ASSERT_TRUE(manager->searchMessages(QStringLiteral("v4"), QString(), 1, &hits, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(hits.size(), 1);
	EXPECT_EQ(hits.first().talker, JViewFixture::GroupTalker());
	ASSERT_TRUE(manager->searchMessages(QStringLiteral("v4"), QString(), 20, &hits, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(hits.size(), 2);
	EXPECT_EQ(hits.at(0).talker, JViewFixture::GroupTalker());
	EXPECT_EQ(hits.at(1).talker, QStringLiteral("alice"));
	manager->closeDatabase();
}

TEST(JViewParserTest, FailsV4SearchWhenAMessageTableIsUnreadable)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const QString table = QStringLiteral("Msg_") + QString::fromLatin1(QCryptographicHash::hash(QByteArrayLiteral("x"), QCryptographicHash::Md5).toHex());
	const QString connectionName = QStringLiteral("wmd_viewparser_drop_v4_table");
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(path);
		ASSERT_TRUE(database.open());
		QSqlQuery setup(database);
		ASSERT_TRUE(setup.exec(QStringLiteral("INSERT INTO SessionTable (username) VALUES ('x')")));
		ASSERT_TRUE(setup.exec(QStringLiteral("CREATE TABLE %1 (local_id INTEGER PRIMARY KEY)").arg(table)));
		database.close();
	}
	QSqlDatabase::removeDatabase(connectionName);
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewSearchHit> hits;
	EXPECT_FALSE(manager->searchMessages(QStringLiteral("hello v4"), QString(), 20, &hits, &errorMessage));
	EXPECT_FALSE(errorMessage.isEmpty());
	manager->closeDatabase();
}

TEST(JViewParserTest, ReadsV4GroupMembersFromRoomBuffer)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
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
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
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

TEST(JViewParserTest, ClassifiesV39Contacts)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewContact> contacts;
	ASSERT_TRUE(manager->getContacts(&contacts, &errorMessage)) << errorMessage.toStdString();
	const JViewContact *alice = FindContact(contacts, QStringLiteral("alice"));
	ASSERT_NE(alice, nullptr);
	EXPECT_EQ(alice->category, JContactCategory::Friend);
	EXPECT_TRUE(alice->hasChatHistory);
	const JViewContact *bob = FindContact(contacts, QStringLiteral("bob"));
	ASSERT_NE(bob, nullptr);
	EXPECT_EQ(bob->category, JContactCategory::Friend);
	EXPECT_FALSE(bob->hasChatHistory);
	const JViewContact *dave = FindContact(contacts, QStringLiteral("dave"));
	ASSERT_NE(dave, nullptr);
	EXPECT_TRUE(dave->hasChatHistory);
	const JViewContact *stranger = FindContact(contacts, QStringLiteral("stranger_person"));
	ASSERT_NE(stranger, nullptr);
	EXPECT_EQ(stranger->category, JContactCategory::Stranger);
	const JViewContact *numeric = FindContact(contacts, QStringLiteral("12345678901"));
	ASSERT_NE(numeric, nullptr);
	EXPECT_EQ(numeric->category, JContactCategory::OfficialAccount);
	const JViewContact *official = FindContact(contacts, QStringLiteral("gh_news"));
	ASSERT_NE(official, nullptr);
	EXPECT_EQ(official->category, JContactCategory::OfficialAccount);
	const JViewContact *system = FindContact(contacts, QStringLiteral("weixin"));
	ASSERT_NE(system, nullptr);
	EXPECT_EQ(system->category, JContactCategory::System);
	const JViewContact *enterprise = FindContact(contacts, QStringLiteral("user@openim"));
	ASSERT_NE(enterprise, nullptr);
	EXPECT_EQ(enterprise->category, JContactCategory::Enterprise);
	const JViewContact *group = FindContact(contacts, QStringLiteral("group_alt@chatroom"));
	ASSERT_NE(group, nullptr);
	EXPECT_EQ(group->category, JContactCategory::Group);
	manager->closeDatabase();
}

TEST(JViewParserTest, ClassifiesV4Contacts)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewContact> contacts;
	ASSERT_TRUE(manager->getContacts(&contacts, &errorMessage)) << errorMessage.toStdString();
	const JViewContact *alice = FindContact(contacts, QStringLiteral("alice"));
	ASSERT_NE(alice, nullptr);
	EXPECT_EQ(alice->category, JContactCategory::Friend);
	EXPECT_TRUE(alice->hasChatHistory);
	const JViewContact *bob = FindContact(contacts, QStringLiteral("bob"));
	ASSERT_NE(bob, nullptr);
	EXPECT_EQ(bob->category, JContactCategory::Stranger);
	EXPECT_FALSE(bob->hasChatHistory);
	const JViewContact *carol = FindContact(contacts, QStringLiteral("carol"));
	ASSERT_NE(carol, nullptr);
	EXPECT_EQ(carol->category, JContactCategory::Group);
	const JViewContact *official = FindContact(contacts, QStringLiteral("gh_news"));
	ASSERT_NE(official, nullptr);
	EXPECT_EQ(official->category, JContactCategory::OfficialAccount);
	const JViewContact *enterprise = FindContact(contacts, QStringLiteral("user@openim"));
	ASSERT_NE(enterprise, nullptr);
	EXPECT_EQ(enterprise->category, JContactCategory::Enterprise);
	const JViewContact *system = FindContact(contacts, QStringLiteral("weixin"));
	ASSERT_NE(system, nullptr);
	EXPECT_EQ(system->category, JContactCategory::System);
	const JViewContact *numeric = FindContact(contacts, QStringLiteral("12345678901"));
	ASSERT_NE(numeric, nullptr);
	EXPECT_EQ(numeric->category, JContactCategory::OfficialAccount);
	const JViewContact *remark = FindContact(contacts, QStringLiteral("remark_only"));
	ASSERT_NE(remark, nullptr);
	EXPECT_EQ(remark->category, JContactCategory::Friend);
	const JViewContact *flagFriend = FindContact(contacts, QStringLiteral("flag_friend"));
	ASSERT_NE(flagFriend, nullptr);
	EXPECT_EQ(flagFriend->category, JContactCategory::Friend);
	const JViewContact *flagStranger = FindContact(contacts, QStringLiteral("flag_stranger"));
	ASSERT_NE(flagStranger, nullptr);
	EXPECT_EQ(flagStranger->category, JContactCategory::Stranger);
	const ComPtr<IJViewPresenter> presenter = JTestCore::ViewPresenter();
	ASSERT_NE(presenter, nullptr);
	const QSet<QString> collapsedGroups;
	const QList<JViewContactRow> rows = presenter->buildContactRows(contacts, QString(), JViewAllContactCategories, collapsedGroups);
	std::int32_t visible = 0;
	for (const JViewContactRow &row : rows)
	{
		if (!row.header)
			++visible;
	}
	EXPECT_EQ(visible, contacts.size());
	manager->closeDatabase();
}

static void ExpectQueryLimits(const QString &path)
{
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewMessageQuery query;
	query.limit = JViewLimits::MaxMessagePageSize + 1;
	QList<JViewMessage> messages;
	JViewMessagePage page;
	EXPECT_FALSE(manager->loadMessages(QStringLiteral("alice"), query, &messages, &page, &errorMessage));
	EXPECT_NE(errorMessage.indexOf(QStringLiteral("上限")), -1);
	query.limit = JViewLimits::MaxMessagePageSize;
	EXPECT_TRUE(manager->loadMessages(QStringLiteral("alice"), query, &messages, &page, &errorMessage))
		<< errorMessage.toStdString();
	EXPECT_FALSE(manager->loadMessagesAround(QStringLiteral("alice"), 0, 0,
		JViewLimits::MaxAroundRadius + 1, &messages, &errorMessage));
	EXPECT_NE(errorMessage.indexOf(QStringLiteral("上限")), -1);
	EXPECT_TRUE(manager->loadMessagesAround(QStringLiteral("alice"), 0, 0,
		JViewLimits::MaxAroundRadius, &messages, &errorMessage)) << errorMessage.toStdString();
	QList<JViewSearchHit> hits;
	EXPECT_FALSE(manager->searchMessages(QStringLiteral("message"), QString(), JViewLimits::MaxSearchLimit + 1,
		&hits, &errorMessage));
	EXPECT_NE(errorMessage.indexOf(QStringLiteral("上限")), -1);
	EXPECT_TRUE(manager->searchMessages(QStringLiteral("message"), QString(), JViewLimits::MaxSearchLimit,
		&hits, &errorMessage)) << errorMessage.toStdString();
	manager->closeDatabase();
}

TEST(JViewParserTest, RejectsOversizedQueriesForV39)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	ExpectQueryLimits(JViewFixture::CreateV39Database(directory.path()));
}

TEST(JViewParserTest, RejectsOversizedQueriesForV4)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewparser-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	ExpectQueryLimits(JViewFixture::CreateV4Database(directory.path()));
}
