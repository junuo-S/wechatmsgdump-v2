#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QStringList>
#include <QUuid>

#include "core_interface.h"
#include "view/parser/chatroomroster.h"
#include "view_interface.h"

namespace
{
bool RealDatabaseAccessible(QString *path)
{
	*path = QDir::currentPath() + QStringLiteral("/run_viewer_integration.flag");
	if (!QFile::exists(*path))
		return false;
	*path = qEnvironmentVariable("WECHATMSGDUMP_VIEW_DB");
	return !path->isEmpty();
}

QList<JChatRoomRosterEntry> LoadRoomRoster(const QString &databasePath, const QString &room)
{
	QList<JChatRoomRosterEntry> roster;
	const QString connection = QStringLiteral("roster_check_%1").arg(QUuid::createUuid().toString());
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
		database.setDatabaseName(databasePath);
		if (database.open())
		{
			QSqlQuery query(database);
			query.prepare(QStringLiteral("SELECT ext_buffer FROM chat_room WHERE username = ?"));
			query.addBindValue(room);
			if (query.exec() && query.next())
				roster = JParseChatRoomRoster(query.value(0).toByteArray());
			database.close();
		}
	}
	QSqlDatabase::removeDatabase(connection);
	return roster;
}
}

TEST(ViewIntegrationTest, ReadsRealGroupMembers)
{
	QString path;
	if (!RealDatabaseAccessible(&path))
		GTEST_SKIP() << "需要 run_viewer_integration.flag 与 WECHATMSGDUMP_VIEW_DB";
	ComPtr<IJCoreEntry> entry(GetCoreEntry());
	ASSERT_NE(entry, nullptr);
	const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
	ASSERT_NE(application, nullptr);
	ComPtr<IJWeChatDBViewManager> manager(application->getViewManager());
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewConversation> conversations;
	ASSERT_TRUE(manager->getConversations(&conversations, &errorMessage)) << errorMessage.toStdString();
	int checkedRooms = 0;
	for (const JViewConversation &conversation : conversations)
	{
		if (!conversation.talker.endsWith(QStringLiteral("@chatroom")))
			continue;
		const QList<JChatRoomRosterEntry> roster = LoadRoomRoster(path, conversation.talker);
		if (roster.isEmpty())
			continue;
		QList<JViewGroupMember> members;
		ASSERT_TRUE(manager->getGroupMembers(conversation.talker, &members, &errorMessage))
			<< conversation.talker.toStdString() << ": " << errorMessage.toStdString();
		ASSERT_EQ(members.size(), roster.size()) << conversation.talker.toStdString();
		QSet<QString> expected;
		for (const JChatRoomRosterEntry &member : roster)
			expected.insert(member.userName);
		QSet<QString> actual;
		for (const JViewGroupMember &member : members)
		{
			EXPECT_FALSE(member.userName.isEmpty()) << conversation.talker.toStdString();
			EXPECT_FALSE(member.name.isEmpty()) << conversation.talker.toStdString();
			actual.insert(member.userName);
		}
		EXPECT_EQ(actual, expected) << conversation.talker.toStdString();
		++checkedRooms;
	}
	EXPECT_GT(checkedRooms, 0);
	manager->closeDatabase();
}
