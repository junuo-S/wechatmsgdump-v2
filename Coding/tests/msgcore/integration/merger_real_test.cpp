#include <gtest/gtest.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QUuid>

#include <functional>

#include "decrypt/merger/wechatdbmerger.h"
#include "view/parser/chatroomroster.h"

namespace
{
bool RealStorageAvailable(QString *directory)
{
	if (!QFile::exists(QDir::currentPath() + QStringLiteral("/run_merge_integration.flag")))
		return false;
	*directory = qEnvironmentVariable("WECHATMSGDUMP_MERGE_DB_DIR");
	return !directory->isEmpty() && QFileInfo(*directory).isDir();
}

QStringList CollectSourceDatabases(const QString &directory)
{
	QStringList paths;
	QDirIterator iterator(directory, QStringList{QStringLiteral("*.db")}, QDir::Files, QDirIterator::Subdirectories);
	while (iterator.hasNext())
		paths.append(QDir::cleanPath(iterator.next()));
	paths.sort();
	return paths;
}

void WithDatabase(const QString &path, const std::function<void(QSqlDatabase &)> &body)
{
	const QString connection = QStringLiteral("real_merge_%1").arg(QUuid::createUuid().toString());
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
		database.setDatabaseName(path);
		if (database.open())
			body(database);
		else
			ADD_FAILURE() << "cannot open " << QFileInfo(path).fileName().toStdString();
		database.close();
	}
	QSqlDatabase::removeDatabase(connection);
}

quint32 CountName2Id(const QString &path)
{
	quint32 count = 0;
	WithDatabase(path,
	             [&count](QSqlDatabase &database)
	             {
		             QSqlQuery query(database);
		             if (query.exec(QStringLiteral("SELECT COUNT(*) FROM name2id")) && query.next())
			             count = query.value(0).toUInt();
	             });
	return count;
}
}

TEST(MergerRealTest, MergesRealStorageWithoutRenumberingAccounts)
{
	QString directory;
	if (!RealStorageAvailable(&directory))
		GTEST_SKIP() << "需要 run_merge_integration.flag 与 WECHATMSGDUMP_MERGE_DB_DIR";
	const QStringList sources = CollectSourceDatabases(directory);
	ASSERT_GT(sources.size(), 0);
	QString contactPath;
	quint32 contactName2IdCount = 0;
	for (const QString &path : sources)
	{
		quint32 count = 0;
		WithDatabase(path,
		             [&count](QSqlDatabase &database)
		             {
			             QSqlQuery probe(database);
			             if (!probe.exec(QStringLiteral("SELECT COUNT(*) FROM name2id")) || !probe.next())
				             return;
			             QSqlQuery contacts(database);
			             if (!contacts.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='contact'")) ||
			                 !contacts.next())
				             return;
			             count = probe.value(0).toUInt();
		             });
		if (count > contactName2IdCount)
		{
			contactPath = path;
			contactName2IdCount = count;
		}
	}
	ASSERT_FALSE(contactPath.isEmpty());
	QTemporaryDir output(QDir::currentPath() + QStringLiteral("/msgcore-realmerge-XXXXXX"));
	ASSERT_TRUE(output.isValid());
	const QString mergedPath = output.filePath(QStringLiteral("merged_db.db"));
	const JMergeReport report = JWeChatDBMerger::merge(sources, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_LE(report.mergedDatabases, static_cast<int>(sources.size()));
	EXPECT_GT(report.mergedDatabases, 1);
	EXPECT_EQ(CountName2Id(mergedPath), contactName2IdCount);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery rooms(database);
		             ASSERT_TRUE(rooms.exec(QStringLiteral("SELECT username, ext_buffer FROM chat_room")));
		             int checkedRooms = 0;
		             int exactRooms = 0;
		             while (rooms.next())
		             {
			             const QString room = rooms.value(0).toString();
			             const QList<JChatRoomRosterEntry> roster = JParseChatRoomRoster(rooms.value(1).toByteArray());
			             if (roster.isEmpty())
				             continue;
			             QSqlQuery members(database);
			             ASSERT_TRUE(members.prepare(QStringLiteral("SELECT member_name FROM wmd_member WHERE room_name = ?")))
			                 << members.lastError().text().toStdString();
			             members.addBindValue(room);
			             ASSERT_TRUE(members.exec()) << members.lastError().text().toStdString();
			             QSet<QString> merged;
			             while (members.next())
			             {
				             const QString member = members.value(0).toString();
				             EXPECT_FALSE(member.isEmpty()) << room.toStdString();
				             merged.insert(member);
			             }
			             QSet<QString> expected;
			             for (const JChatRoomRosterEntry &entry : roster)
				             expected.insert(entry.userName);
			             const int missing = static_cast<int>((expected - merged).size());
			             const int extra = static_cast<int>((merged - expected).size());
			             EXPECT_LE(missing, 1) << room.toStdString();
			             EXPECT_LE(extra, 1) << room.toStdString();
			             if (missing == 0 && extra == 0)
				             ++exactRooms;
			             ++checkedRooms;
		             }
		             EXPECT_GT(checkedRooms, 0);
		             EXPECT_GT(exactRooms * 10, checkedRooms * 9);
	             });
}
