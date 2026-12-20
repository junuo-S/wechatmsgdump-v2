#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>

#include "view/database/schemaprober.h"
#include "view/database/sqliteconnection.h"
#include "view/database/viewlocator.h"
#include "viewfixture.h"

static QString CreatePlainDatabase(const QString &directory, const QString &name = QStringLiteral("plain.db"))
{
	const QString path = QDir(directory).filePath(name);
	const QString connectionName = QStringLiteral("wmd_view_plain");
	QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
	database.setDatabaseName(path);
	if (!database.open())
		return QString();
	QSqlQuery query(database);
	query.exec(QStringLiteral("CREATE TABLE foo (id INTEGER)"));
	database.close();
	database = QSqlDatabase();
	QSqlDatabase::removeDatabase(connectionName);
	return path;
}

TEST(JViewDatabaseTest, ProbesV39Fixture)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewdb-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	JSqliteConnection connection;
	QString errorMessage;
	ASSERT_TRUE(connection.open(path, &errorMessage)) << errorMessage.toStdString();
	JSchemaProfile profile;
	ASSERT_TRUE(JSchemaProber::probe(connection, &profile, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(profile.version, WeChatVersion::V39Version);
	EXPECT_FALSE(profile.versionLabel.isEmpty());
	EXPECT_TRUE(profile.hasSessions);
	EXPECT_TRUE(profile.hasContacts);
	EXPECT_TRUE(profile.hasSearch);
	EXPECT_EQ(profile.messageTableCount, 0u);
	connection.close();
}

TEST(JViewDatabaseTest, ProbesV4Fixture)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewdb-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	JSqliteConnection connection;
	QString errorMessage;
	ASSERT_TRUE(connection.open(path, &errorMessage)) << errorMessage.toStdString();
	JSchemaProfile profile;
	ASSERT_TRUE(JSchemaProber::probe(connection, &profile, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(profile.version, WeChatVersion::V4Version);
	EXPECT_EQ(profile.messageTableCount, 2u);
	EXPECT_TRUE(profile.hasAvatars);
	EXPECT_TRUE(profile.hasGroupMembers);
	connection.close();
}

TEST(JViewDatabaseTest, RejectsUnknownSchema)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewdb-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = CreatePlainDatabase(directory.path());
	ASSERT_FALSE(path.isEmpty());
	JSqliteConnection connection;
	QString errorMessage;
	ASSERT_TRUE(connection.open(path, &errorMessage)) << errorMessage.toStdString();
	JSchemaProfile profile;
	EXPECT_FALSE(JSchemaProber::probe(connection, &profile, &errorMessage));
	EXPECT_TRUE(errorMessage.contains(QStringLiteral("暂不支持")));
	connection.close();
}

TEST(JViewDatabaseTest, RejectsNonSqliteFile)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewdb-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = QDir(directory.path()).filePath(QStringLiteral("notes.txt"));
	QFile file(path);
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write("not a database");
	file.close();
	JSqliteConnection connection;
	QString errorMessage;
	EXPECT_FALSE(connection.open(path, &errorMessage));
	EXPECT_TRUE(errorMessage.contains(QStringLiteral("不是已解密")));
}

TEST(JViewDatabaseTest, OpensUriSensitivePaths)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewdb-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QStringList names{
		QStringLiteral("hash#name%.db"),
		QStringLiteral("literal%20name.db"),
		QStringLiteral("中文 空格.db"),
	};
	for (const QString &name : names)
	{
		const QString path = CreatePlainDatabase(directory.path(), name);
		ASSERT_FALSE(path.isEmpty());
		JSqliteConnection connection;
		QString errorMessage;
		ASSERT_TRUE(connection.open(path, &errorMessage)) << errorMessage.toStdString();
		bool hasTable = false;
		ASSERT_TRUE(connection.hasTable(QStringLiteral("foo"), &hasTable, &errorMessage)) << errorMessage.toStdString();
		EXPECT_TRUE(hasTable) << name.toStdString();
		connection.close();
	}
}

TEST(JViewDatabaseTest, LocatesExplicitFileAndDirectory)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewdb-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	JViewLocation location;
	QString errorMessage;
	ASSERT_TRUE(JViewLocator::locate(path, QString(), QString(), &location, &errorMessage));
	EXPECT_EQ(QFileInfo(location.path).absoluteFilePath(), QFileInfo(path).absoluteFilePath());
	EXPECT_FALSE(location.sourceLabel.isEmpty());
	ASSERT_TRUE(JViewLocator::locate(directory.path(), QString(), QString(), &location, &errorMessage));
	EXPECT_EQ(QFileInfo(location.path).fileName(), QStringLiteral("merged_db.db"));
}

TEST(JViewDatabaseTest, ReportsMissingDatabase)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-viewdb-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString empty = QDir(directory.path()).filePath(QStringLiteral("empty"));
	ASSERT_TRUE(QDir().mkpath(empty));
	JViewLocation location;
	QString errorMessage;
	EXPECT_FALSE(JViewLocator::locate(QString(), QString(), empty, &location, &errorMessage));
	EXPECT_TRUE(errorMessage.contains(QStringLiteral("未找到")));
}
