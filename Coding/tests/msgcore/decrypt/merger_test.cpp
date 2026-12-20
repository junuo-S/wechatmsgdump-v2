#include <gtest/gtest.h>

#define NOMINMAX
#include <windows.h>

#include <QCoreApplication>
#include <QDir>
#include <QList>
#include <QPair>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>
#include <QVariant>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "decrypt/merger/wechatdbmerger.h"

class JMergerTestEnvironment : public ::testing::Environment
{
public:
	void SetUp() override
	{
		static int argc = 1;
		static char applicationName[] = "msgcore_tests";
		static char *argv[] = {applicationName, nullptr};
		m_application = std::make_unique<QCoreApplication>(argc, argv);
	}
	void TearDown() override
	{
		m_application.reset();
	}

private:
	std::unique_ptr<QCoreApplication> m_application;
};

const bool s_mergerEnvironment = ::testing::AddGlobalTestEnvironment(new JMergerTestEnvironment);

namespace
{
void WithDatabase(const QString &path, const std::function<void(QSqlDatabase &)> &body)
{
	const QString connection = QStringLiteral("merge_test_%1").arg(QUuid::createUuid().toString());
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
		database.setDatabaseName(path);
		EXPECT_TRUE(database.open()) << database.lastError().text().toStdString();
		body(database);
		database.close();
	}
	QSqlDatabase::removeDatabase(connection);
}

void CreateSourceDatabase(const QString &path, const QList<QPair<int, QString>> &rows)
{
	WithDatabase(path,
	             [&rows](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral(
		                 "CREATE TABLE message (id INTEGER PRIMARY KEY, talker TEXT NOT NULL, score REAL DEFAULT 0.5, payload BLOB)")));
		             QSqlQuery insert(database);
		             ASSERT_TRUE(insert.prepare(QStringLiteral("INSERT INTO message (id, talker) VALUES (?, ?)")));
		             for (const QPair<int, QString> &row : rows)
		             {
			             insert.addBindValue(row.first);
			             insert.addBindValue(row.second);
			             ASSERT_TRUE(insert.exec()) << insert.lastError().text().toStdString();
		             }
	             });
}
}

TEST(MergerTest, KeepsColumnTypesAndEveryRow)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString firstPath = directory.filePath(QStringLiteral("first.db"));
	const QString secondPath = directory.filePath(QStringLiteral("second.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	CreateSourceDatabase(firstPath, {{1, QStringLiteral("alice")}, {2, QStringLiteral("bob")}});
	CreateSourceDatabase(secondPath, {{2, QStringLiteral("bob")}, {3, QStringLiteral("carol")}});
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{firstPath, secondPath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_TRUE(report.succeeded);
	EXPECT_EQ(report.mergedDatabases, 2);
	EXPECT_EQ(report.failedTables, 0);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery tableInfo(database);
		             ASSERT_TRUE(tableInfo.exec(QStringLiteral("PRAGMA main.table_info(message)")));
		             int columns = 0;
		             int primaryKeyCount = 0;
		             QString idType;
		             QString talkerType;
		             int talkerNotNull = 0;
		             while (tableInfo.next())
		             {
			             ++columns;
			             const QString name = tableInfo.value(1).toString();
			             if (name == QStringLiteral("id"))
			             {
				             idType = tableInfo.value(2).toString();
				             primaryKeyCount = tableInfo.value(5).toInt();
			             }
			             if (name == QStringLiteral("talker"))
			             {
				             talkerType = tableInfo.value(2).toString();
				             talkerNotNull = tableInfo.value(3).toInt();
			             }
		             }
		             EXPECT_EQ(columns, 4);
		             EXPECT_EQ(primaryKeyCount, 0);
		             EXPECT_EQ(talkerNotNull, 0);
		             EXPECT_EQ(idType, QStringLiteral("INTEGER"));
		             EXPECT_EQ(talkerType, QStringLiteral("TEXT"));
		             QSqlQuery count(database);
		             ASSERT_TRUE(count.exec(QStringLiteral("SELECT COUNT(*) FROM main.message")));
		             ASSERT_TRUE(count.next());
		             EXPECT_EQ(count.value(0).toInt(), 4);
		             QSqlQuery duplicates(database);
		             ASSERT_TRUE(duplicates.exec(QStringLiteral("SELECT COUNT(*) FROM main.message WHERE id = 2")));
		             ASSERT_TRUE(duplicates.next());
		             EXPECT_EQ(duplicates.value(0).toInt(), 2);
		             QSqlQuery score(database);
		             ASSERT_TRUE(score.exec(QStringLiteral("SELECT score FROM main.message WHERE id = 1")));
		             ASSERT_TRUE(score.next());
		             EXPECT_DOUBLE_EQ(score.value(0).toDouble(), 0.5);
	             });
}

TEST(MergerTest, MergesTablesWhoseOwnConstraintsWouldRejectTheRows)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString strictPath = directory.filePath(QStringLiteral("strict.db"));
	const QString brokenPath = directory.filePath(QStringLiteral("broken.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	WithDatabase(strictPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE item (value INTEGER) STRICT")));
	             });
	WithDatabase(brokenPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE extra (tag TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE item (value INTEGER)")));
		             QSqlQuery insert(database);
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO extra (tag) VALUES ('kept')")));
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO item (value) VALUES ('abc')")));
	             });
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{strictPath, brokenPath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_EQ(report.mergedDatabases, 2);
	EXPECT_EQ(report.failedTables, 0);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery tables(database);
		             ASSERT_TRUE(tables.exec(QStringLiteral("SELECT name FROM main.sqlite_master WHERE type='table' AND name='extra'")));
		             EXPECT_TRUE(tables.next());
		             QSqlQuery count(database);
		             ASSERT_TRUE(count.exec(QStringLiteral("SELECT COUNT(*) FROM main.item")));
		             ASSERT_TRUE(count.next());
		             EXPECT_EQ(count.value(0).toInt(), 1);
	             });
}

TEST(MergerTest, KeepsMergingAfterAFailedAttach)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString firstPath = directory.filePath(QStringLiteral("first.db"));
	const QString secondPath = directory.filePath(QStringLiteral("second.db"));
	const QString brokenPath = directory.filePath(QStringLiteral("absent/broken.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	CreateSourceDatabase(firstPath, {{1, QStringLiteral("alice")}});
	CreateSourceDatabase(secondPath, {{2, QStringLiteral("bob")}});
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{firstPath, brokenPath, secondPath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_EQ(report.mergedDatabases, 2);
	EXPECT_FALSE(report.succeeded);
	EXPECT_EQ(report.failedDatabases, 1);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery count(database);
		             ASSERT_TRUE(count.exec(QStringLiteral("SELECT COUNT(*) FROM main.message")));
		             ASSERT_TRUE(count.next());
		             EXPECT_EQ(count.value(0).toInt(), 2);
		             QSqlQuery attached(database);
		             ASSERT_TRUE(attached.exec(QStringLiteral("PRAGMA database_list")));
		             int sources = 0;
		             while (attached.next())
		             {
			             if (attached.value(1).toString() == QStringLiteral("src"))
				             ++sources;
		             }
		             EXPECT_EQ(sources, 0);
	             });
}

TEST(MergerTest, RollsBackOneFailedSourceAndContinues)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString firstPath = directory.filePath(QStringLiteral("first.db"));
	const QString brokenPath = directory.filePath(QStringLiteral("broken.db"));
	const QString lastPath = directory.filePath(QStringLiteral("last.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	CreateSourceDatabase(firstPath, {{1, QStringLiteral("alice")}});
	WithDatabase(firstPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE Name2Id (user_name TEXT)")));
	             });
	WithDatabase(brokenPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE aaa_extra (tag TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE wmd_sender (table_name TEXT, local_id INTEGER, user_name TEXT)")));
		             QSqlQuery insert(database);
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO aaa_extra (tag) VALUES ('rolled back')")));
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO wmd_sender VALUES (NULL, NULL, NULL)")));
	             });
	CreateSourceDatabase(lastPath, {{3, QStringLiteral("carol")}});
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{firstPath, brokenPath, lastPath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_FALSE(report.succeeded);
	EXPECT_EQ(report.mergedDatabases, 2);
	EXPECT_EQ(report.failedDatabases, 1);
	EXPECT_EQ(report.failedTables, 1);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery extra(database);
		             ASSERT_TRUE(extra.exec(QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='aaa_extra'")));
		             ASSERT_TRUE(extra.next());
		             EXPECT_EQ(extra.value(0).toInt(), 0);
		             QSqlQuery count(database);
		             ASSERT_TRUE(count.exec(QStringLiteral("SELECT COUNT(*) FROM main.message")));
		             ASSERT_TRUE(count.next());
		             EXPECT_EQ(count.value(0).toInt(), 2);
	             });
}

TEST(MergerTest, ReportsProgressForEverySourceDatabase)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString firstPath = directory.filePath(QStringLiteral("first.db"));
	const QString secondPath = directory.filePath(QStringLiteral("second.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	CreateSourceDatabase(firstPath, {{1, QStringLiteral("alice")}});
	CreateSourceDatabase(secondPath, {{2, QStringLiteral("bob")}});
	std::vector<std::pair<int, int>> steps;
	JWeChatDBMerger::merge(QStringList{firstPath, secondPath}, mergedPath,
	                       [&steps](int done, int total)
	                       {
		                       steps.emplace_back(done, total);
	                       });
	ASSERT_EQ(steps.size(), 2U);
	EXPECT_EQ(steps.at(0).first, 1);
	EXPECT_EQ(steps.at(0).second, 2);
	EXPECT_EQ(steps.at(1).first, 2);
	EXPECT_EQ(steps.at(1).second, 2);
}

TEST(MergerTest, ReportsFailureWhenTheOutputFileCannotBeReplaced)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("first.db"));
	CreateSourceDatabase(sourcePath, {{1, QStringLiteral("alice")}});
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	CreateSourceDatabase(mergedPath, {{1, QStringLiteral("stale")}});
	HANDLE holder = CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(mergedPath).utf16()), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
	                            FILE_ATTRIBUTE_NORMAL, nullptr);
	ASSERT_NE(holder, INVALID_HANDLE_VALUE);
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{sourcePath}, mergedPath, {});
	CloseHandle(holder);
	EXPECT_FALSE(report.created);
	EXPECT_EQ(report.mergedDatabases, 0);
	EXPECT_EQ(report.failedTables, 0);
}

TEST(MergerTest, KeepsContactIdIndexAndResolvesGroupMembers)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString contactPath = directory.filePath(QStringLiteral("contact.db"));
	const QString ftsPath = directory.filePath(QStringLiteral("contact_fts.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	WithDatabase(contactPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE contact (username TEXT NOT NULL, nick_name TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE name2id (username TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE chat_room (id INTEGER PRIMARY KEY, username TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE chatroom_member (room_id INTEGER, member_id INTEGER)")));
		             QSqlQuery insert(database);
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO contact (username, nick_name) VALUES "
		                                                    "('wxid_alpha', 'Alpha'), ('wxid_beta', 'Beta'), ('wxid_gamma', 'Gamma')")));
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO name2id (username) VALUES "
		                                                    "('wxid_alpha'), ('wxid_beta'), ('wxid_gamma')")));
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO chat_room (id, username) VALUES (1, 'room@chatroom')")));
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO chatroom_member (room_id, member_id) VALUES (1, 1), (1, 2), (1, 3)")));
	             });
	WithDatabase(ftsPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE name2id (user_name TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE message_fts_v3 (content TEXT)")));
		             QSqlQuery insert(database);
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO name2id (user_name) VALUES "
		                                                    "('fts_one'), ('fts_two'), ('fts_three')")));
		             ASSERT_TRUE(insert.exec(QStringLiteral("INSERT INTO message_fts_v3 (content) VALUES ('hello')")));
	             });
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{contactPath, ftsPath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_EQ(report.mergedDatabases, 2);
	EXPECT_EQ(report.failedTables, 0);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery ids(database);
		             ASSERT_TRUE(ids.exec(QStringLiteral("SELECT COUNT(*) FROM main.name2id")));
		             ASSERT_TRUE(ids.next());
		             EXPECT_EQ(ids.value(0).toInt(), 3);
		             QSqlQuery members(database);
		             ASSERT_TRUE(members.exec(QStringLiteral(
		                 "SELECT member_name FROM main.wmd_member WHERE room_name = 'room@chatroom' ORDER BY member_name")));
		             QStringList names;
		             while (members.next())
			             names.append(members.value(0).toString());
		             EXPECT_EQ(names, QStringList({QStringLiteral("wxid_alpha"), QStringLiteral("wxid_beta"), QStringLiteral("wxid_gamma")}));
		             QSqlQuery indexed(database);
		             ASSERT_TRUE(indexed.exec(QStringLiteral("SELECT username FROM main.name2id WHERE rowid = 1")));
		             ASSERT_TRUE(indexed.next());
		             EXPECT_EQ(indexed.value(0).toString(), QStringLiteral("wxid_alpha"));
	             });
}

TEST(MergerTest, EmbedsSenderNamesFromTheSourceNameIndex)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("msg.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	WithDatabase(sourcePath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE Name2Id (user_name TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE Msg_deadbeef (real_sender_id INTEGER, content TEXT)")));
		             QSqlQuery insert(database);
		             ASSERT_TRUE(insert.exec(QStringLiteral(
		                 "INSERT INTO Name2Id (rowid, user_name) VALUES (2, 'wxid_self'), (4, 'wxid_peer')")));
		             ASSERT_TRUE(insert.exec(QStringLiteral(
		                 "INSERT INTO Msg_deadbeef (real_sender_id, content) VALUES (2, 'a'), (4, 'b'), (2, 'c')")));
	             });
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{sourcePath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery query(database);
		             ASSERT_TRUE(query.exec(QStringLiteral(
		                 "SELECT table_name, local_id, user_name FROM main.wmd_sender ORDER BY local_id")));
		             QStringList rows;
		             while (query.next())
			             rows.append(QStringLiteral("%1:%2:%3").arg(query.value(0).toString(),
			                 QString::number(query.value(1).toInt()), query.value(2).toString()));
		             ASSERT_EQ(rows.size(), 2);
		             EXPECT_TRUE(rows.at(0).endsWith(QStringLiteral("wxid_self")));
		             EXPECT_TRUE(rows.at(1).endsWith(QStringLiteral("wxid_peer")));
	             });
}

TEST(MergerTest, EmbedsTheSelfUserNameFromTheAccountFolder)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	ASSERT_TRUE(QDir(directory.path()).mkpath(QStringLiteral("wxid_owner/decrypted")));
	const QString sourcePath = directory.filePath(QStringLiteral("wxid_owner/decrypted/message.db"));
	CreateSourceDatabase(sourcePath, {{1, QStringLiteral("wxid_owner")}});
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{sourcePath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery query(database);
		             ASSERT_TRUE(query.exec(QStringLiteral("SELECT user_name FROM main.wmd_self")));
		             ASSERT_TRUE(query.next());
		             EXPECT_EQ(query.value(0).toString(), QStringLiteral("wxid_owner"));
	             });
}

TEST(MergerTest, CreatesNonUniqueIndexesForMergedQueryPaths)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("msg.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	WithDatabase(sourcePath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral(
		                 "CREATE TABLE MSG (localId INTEGER PRIMARY KEY, StrTalker TEXT, CreateTime INTEGER)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE Msg_deadbeef (local_id INTEGER PRIMARY KEY, create_time INTEGER)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE chat_room (username TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE head_image (username TEXT, update_time INTEGER)")));
	             });
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{sourcePath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_TRUE(report.succeeded);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery indexes(database);
		             ASSERT_TRUE(indexes.exec(QStringLiteral(
		                 "SELECT name FROM main.sqlite_master WHERE type = 'index' AND name LIKE 'wmd_idx_%' ORDER BY name")));
		             QStringList names;
		             while (indexes.next())
			             names.append(indexes.value(0).toString());
		             EXPECT_EQ(names,
		                 QStringList({QStringLiteral("wmd_idx_Msg_deadbeef_time"), QStringLiteral("wmd_idx_chat_room_username"),
		                     QStringLiteral("wmd_idx_head_image_user"), QStringLiteral("wmd_idx_msg_talker_time"),
		                     QStringLiteral("wmd_idx_msg_time")}));
		             for (const QString &table : {QStringLiteral("MSG"), QStringLiteral("Msg_deadbeef")})
		             {
			             QSqlQuery list(database);
			             ASSERT_TRUE(list.exec(QStringLiteral("PRAGMA main.index_list(%1)").arg(table)));
			             while (list.next())
			             {
				             if (list.value(1).toString().startsWith(QStringLiteral("wmd_idx_")))
					             EXPECT_EQ(list.value(2).toInt(), 0) << table.toStdString();
			             }
		             }
	             });
}

TEST(MergerTest, RollsBackTheWholeSourceWhenSenderNamesCannotBeEmbedded)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-merger-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("msg.db"));
	const QString mergedPath = directory.filePath(QStringLiteral("merged.db"));
	WithDatabase(sourcePath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery create(database);
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE Name2Id (user_name TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE Msg_deadbeef (real_sender_id INTEGER)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("CREATE TABLE wmd_sender (unexpected TEXT)")));
		             ASSERT_TRUE(create.exec(QStringLiteral("INSERT INTO Name2Id (rowid, user_name) VALUES (1, 'wxid_peer')")));
	             });
	const JMergeReport report = JWeChatDBMerger::merge(QStringList{sourcePath}, mergedPath, std::function<void(int, int)>());
	EXPECT_TRUE(report.created);
	EXPECT_FALSE(report.succeeded);
	EXPECT_EQ(report.failedDatabases, 1);
	EXPECT_EQ(report.mergedDatabases, 0);
	WithDatabase(mergedPath,
	             [](QSqlDatabase &database)
	             {
		             QSqlQuery tables(database);
		             ASSERT_TRUE(tables.exec(QStringLiteral("SELECT COUNT(*) FROM main.sqlite_master WHERE type = 'table' AND name = 'Msg_deadbeef'")));
		             ASSERT_TRUE(tables.next());
		             EXPECT_EQ(tables.value(0).toInt(), 0);
	             });
}
