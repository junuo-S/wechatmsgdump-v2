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
#include <memory>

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
	QMap<qint64, QString> sourceAccounts;
	for (const QString &path : sources)
	{
		quint32 count = 0;
		QMap<qint64, QString> accounts;
		WithDatabase(path,
		             [&count, &accounts](QSqlDatabase &database)
		             {
			             QSqlQuery contacts(database);
			             if (!contacts.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='contact'")) ||
			                 !contacts.next())
				             return;
			             QSqlQuery probe(database);
			             if (!probe.exec(QStringLiteral("SELECT COUNT(*) FROM name2id")) || !probe.next())
				             return;
			             count = probe.value(0).toUInt();
			             QSqlQuery sample(database);
			             if (sample.exec(QStringLiteral("SELECT rowid, username FROM name2id ORDER BY rowid LIMIT 5")))
				             while (sample.next())
					             accounts.insert(sample.value(0).toLongLong(), sample.value(1).toString());
		             });
		if (count > contactName2IdCount)
		{
			contactPath = path;
			contactName2IdCount = count;
			sourceAccounts = accounts;
		}
	}
	ASSERT_FALSE(contactPath.isEmpty());
	std::unique_ptr<QTemporaryDir> output;
	QString mergedPath = qEnvironmentVariable("WECHATMSGDUMP_MERGE_OUTPUT");
	if (mergedPath.isEmpty())
	{
		output = std::make_unique<QTemporaryDir>(QDir::currentPath() + QStringLiteral("/msgcore-realmerge-XXXXXX"));
		ASSERT_TRUE(output->isValid());
		mergedPath = output->filePath(QStringLiteral("merged_db.db"));
	}
	const JMergeReport report = JWeChatDBMerger::merge(sources, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_LE(report.mergedDatabases, static_cast<int>(sources.size()));
	EXPECT_GT(report.mergedDatabases, 1);
	EXPECT_EQ(CountName2Id(mergedPath), contactName2IdCount);
	WithDatabase(mergedPath,
	             [&sourceAccounts](QSqlDatabase &database)
	             {
		             for (auto it = sourceAccounts.constBegin(); it != sourceAccounts.constEnd(); ++it)
		             {
			             QSqlQuery query(database);
			             ASSERT_TRUE(query.prepare(QStringLiteral("SELECT username FROM name2id WHERE rowid = ?"))) << query.lastError().text().toStdString();
			             query.addBindValue(it.key());
			             ASSERT_TRUE(query.exec()) << query.lastError().text().toStdString();
			             ASSERT_TRUE(query.next()) << "missing rowid " << it.key();
			             EXPECT_EQ(query.value(0).toString(), it.value());
		             }
	             });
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
