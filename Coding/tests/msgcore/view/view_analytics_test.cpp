#include <gtest/gtest.h>

#include <atomic>
#include <memory>

#include <QCryptographicHash>
#include <QDir>
#include <QList>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>

#include "core_interface.h"
#include "core_interface.h"
#include "core_types.h"
#include "viewfixture.h"
#include "view/analytics/keywordextractor.h"
#include "../support/coreaccess.h"

static std::int64_t TypeCount(const JViewAnalyticsReport &report, JMessageType type)
{
	for (const JViewAnalyticsTypeCount &row : report.types)
	{
		if (row.type == type)
			return row.count;
	}
	return 0;
}

static bool HasKeyword(const JViewAnalyticsReport &report, const QString &word)
{
	for (const JViewAnalyticsKeyword &keyword : report.keywords)
	{
		if (keyword.word == word)
			return true;
	}
	return false;
}

static const JViewAnalyticsEmoji *FindEmoji(const JViewAnalyticsReport &report, const QString &label)
{
	for (const JViewAnalyticsEmoji &emoji : report.emojis)
	{
		if (emoji.label == label)
			return &emoji;
	}
	return nullptr;
}

static std::int64_t HourTotal(const JViewAnalyticsReport &report)
{
	std::int64_t total = 0;
	for (const JViewAnalyticsHourCount &hour : report.hours)
		total += hour.count;
	return total;
}

TEST(ViewAnalytics, KeywordExtractorKeepsVariableCjkLengths)
{
	JKeywordExtractor extractor;
	for (int index = 0; index < 5; ++index)
		extractor.feed(QStringLiteral("今天天气很好，生日快乐！生日快乐！"));
	const QList<JViewAnalyticsKeyword> keywords = extractor.top(30);
	ASSERT_FALSE(keywords.isEmpty());
	bool hasFourCharacterWord = false;
	bool allTwoCharacters = true;
	for (const JViewAnalyticsKeyword &keyword : keywords)
	{
		if (keyword.word == QStringLiteral("生日快乐") && keyword.count >= 10)
			hasFourCharacterWord = true;
		if (keyword.word.size() != 2)
			allTwoCharacters = false;
	}
	EXPECT_TRUE(hasFourCharacterWord);
	EXPECT_FALSE(allTwoCharacters);
}

TEST(ViewAnalytics, KeywordExtractorDropsFillerAndBoundaryFragments)
{
	JKeywordExtractor extractor;
	for (int index = 0; index < 5; ++index)
		extractor.feed(QStringLiteral("我们一起去吃饭吧，我也不知道怎么办，哈哈哈哈，天气不错，生日快乐！"));
	const QList<JViewAnalyticsKeyword> keywords = extractor.top(50);
	const auto has = [&keywords](const QString &word) {
		for (const JViewAnalyticsKeyword &keyword : keywords)
		{
			if (keyword.word == word)
				return true;
		}
		return false;
	};
	EXPECT_TRUE(has(QStringLiteral("吃饭")));
	EXPECT_TRUE(has(QStringLiteral("天气")));
	EXPECT_TRUE(has(QStringLiteral("生日快乐")));
	EXPECT_FALSE(has(QStringLiteral("起去吃饭")));
	EXPECT_FALSE(has(QStringLiteral("不知道")));
	EXPECT_FALSE(has(QStringLiteral("怎么办")));
	EXPECT_FALSE(has(QStringLiteral("我们")));
	EXPECT_FALSE(has(QStringLiteral("哈哈")));
}

TEST(ViewAnalytics, KeywordExtractorSkipsCatalogEmojiAliases)
{
	JKeywordExtractor extractor;
	const QString text = QStringLiteral("生日快乐[旺柴]！生日快乐[微笑]");
	extractor.feed(text);
	const QList<JViewAnalyticsKeyword> keywords = extractor.top(30);
	bool hasLongerWord = false;
	bool hasEmojiAlias = false;
	for (const JViewAnalyticsKeyword &keyword : keywords)
	{
		if (keyword.word == QStringLiteral("生日快乐"))
		{
			hasLongerWord = true;
			EXPECT_EQ(keyword.count, 2);
		}
		if (keyword.word == QStringLiteral("旺柴") || keyword.word == QStringLiteral("微笑"))
			hasEmojiAlias = true;
	}
	EXPECT_TRUE(hasLongerWord);
	EXPECT_FALSE(hasEmojiAlias);
	EXPECT_EQ(extractor.chars(), text.size());
	JKeywordExtractor separated;
	separated.feed(QStringLiteral("生日[旺柴]快乐"));
	for (const JViewAnalyticsKeyword &keyword : separated.top(30))
		EXPECT_NE(keyword.word, QStringLiteral("生日快乐"));
	JKeywordExtractor unknown;
	unknown.feed(QStringLiteral("hello [abcd]"));
	bool hasUnknownAliasText = false;
	for (const JViewAnalyticsKeyword &keyword : unknown.top(10))
	{
		if (keyword.word == QStringLiteral("abcd"))
			hasUnknownAliasText = true;
	}
	EXPECT_TRUE(hasUnknownAliasText);
}

TEST(ViewAnalytics, ConversationScopeV39)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-v39-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_TRUE(report.conversationScope);
	EXPECT_EQ(report.talker, QStringLiteral("alice"));
	EXPECT_EQ(report.total, 6);
	EXPECT_EQ(report.sent, 1);
	EXPECT_EQ(report.received, 5);
	EXPECT_TRUE(report.sentAvailable);
	EXPECT_EQ(report.activeDays, 1);
	EXPECT_EQ(report.days.size(), 1);
	ASSERT_EQ(report.hours.size(), 24);
	EXPECT_EQ(HourTotal(report), report.total);
	EXPECT_EQ(TypeCount(report, JMessageType::Text), 2);
	EXPECT_EQ(TypeCount(report, JMessageType::Image), 1);
	EXPECT_EQ(TypeCount(report, JMessageType::Link), 2);
	EXPECT_EQ(TypeCount(report, JMessageType::SystemNotice), 1);
	EXPECT_EQ(report.longestStreakDays, 1u);
	EXPECT_EQ(report.longestGapDays, 0u);
	EXPECT_GE(report.firstTime, 1);
	EXPECT_LE(report.firstTime, report.lastTime);
	manager->closeDatabase();
}

TEST(ViewAnalytics, GlobalScopeV39)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-global-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.topConversationLimit = 5;
	QList<JViewConversation> conversations;
	JViewConversation alice;
	alice.talker = QStringLiteral("alice");
	alice.name = QStringLiteral("Alice");
	conversations.append(alice);
	JViewConversation team;
	team.talker = JViewFixture::GroupTalker();
	team.name = QStringLiteral("Team");
	conversations.append(team);
	JViewConversation dave;
	dave.talker = QStringLiteral("dave");
	dave.name = QStringLiteral("Dave");
	conversations.append(dave);
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, conversations, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 10);
	EXPECT_EQ(report.sent, 2);
	EXPECT_EQ(report.received, 8);
	EXPECT_EQ(report.conversations, 3);
	EXPECT_EQ(report.scannedTables, 3);
	ASSERT_EQ(report.days.size(), 1);
	ASSERT_EQ(report.topConversations.size(), 3);
	EXPECT_EQ(report.topConversations.first().talker, QStringLiteral("alice"));
	EXPECT_EQ(report.topConversations.first().count, 6);
	EXPECT_EQ(report.topConversations.first().displayName, QStringLiteral("Alice"));
	EXPECT_FALSE(report.keywordsAvailable);
	EXPECT_FALSE(report.emojisAvailable);
	EXPECT_TRUE(report.emojis.isEmpty());
	manager->closeDatabase();
}

TEST(ViewAnalytics, SelectedTalkersV39)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-selected-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.talkers = {QStringLiteral("alice"), JViewFixture::GroupTalker()};
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 9);
	EXPECT_EQ(report.sent, 2);
	EXPECT_EQ(report.conversations, 2);
	ASSERT_EQ(report.topConversations.size(), 2);
	EXPECT_EQ(report.topConversations.first().talker, QStringLiteral("alice"));
	manager->closeDatabase();
}

TEST(ViewAnalytics, KeywordsV39)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-keywords-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	request.includeKeywords = true;
	request.keywordLimit = 10;
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_TRUE(report.keywordsAvailable);
	EXPECT_FALSE(report.keywords.isEmpty());
	EXPECT_TRUE(HasKeyword(report, QStringLiteral("hello")));
	EXPECT_TRUE(HasKeyword(report, QStringLiteral("reply")));
	EXPECT_EQ(report.textCount, 2);
	EXPECT_GT(report.textChars, 0);
	EXPECT_LE(report.keywords.size(), 10);
	manager->closeDatabase();
}

TEST(ViewAnalytics, ConversationScopeV4)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-v4-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	request.includeKeywords = true;
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 5);
	EXPECT_EQ(report.sent, 2);
	EXPECT_EQ(report.received, 3);
	EXPECT_EQ(TypeCount(report, JMessageType::Text), 2);
	EXPECT_EQ(TypeCount(report, JMessageType::Image), 1);
	EXPECT_EQ(TypeCount(report, JMessageType::Unknown), 2);
	EXPECT_TRUE(HasKeyword(report, QStringLiteral("hello")));
	const QString groupTalker = JViewFixture::GroupTalker();
	request.talker = groupTalker;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 2);
	EXPECT_EQ(report.sent, 0);
	manager->closeDatabase();
}

TEST(ViewAnalytics, EmojisV4)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-emojis-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	request.includeEmojis = true;
	request.emojiLimit = 10;
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_TRUE(report.emojisAvailable);
	EXPECT_FALSE(report.keywordsAvailable);
	EXPECT_TRUE(report.keywords.isEmpty());
	ASSERT_EQ(report.emojis.size(), 3);
	EXPECT_EQ(report.emojis.at(0).label, QStringLiteral("[旺柴]"));
	const JViewAnalyticsEmoji *chai = FindEmoji(report, QStringLiteral("[旺柴]"));
	ASSERT_NE(chai, nullptr);
	EXPECT_EQ(chai->count, 2);
	EXPECT_FALSE(chai->emojiId.isEmpty());
	EXPECT_TRUE(chai->emojiAsset.startsWith(QStringLiteral("qrc:/emoji/")));
	const JViewAnalyticsEmoji *blush = FindEmoji(report, QStringLiteral("[Blush]"));
	ASSERT_NE(blush, nullptr);
	EXPECT_EQ(blush->count, 1);
	const JViewAnalyticsEmoji *smile = FindEmoji(report, QStringLiteral("[微笑]"));
	ASSERT_NE(smile, nullptr);
	EXPECT_EQ(smile->count, 1);
	request.emojiLimit = 1;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	ASSERT_EQ(report.emojis.size(), 1);
	EXPECT_EQ(report.emojis.first().label, QStringLiteral("[旺柴]"));
	manager->closeDatabase();
}

TEST(ViewAnalytics, EmojiScanDoesNotApplyKeywordTextFilters)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-emoji-text-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const QString table = QStringLiteral("Msg_")
		+ QString::fromLatin1(QCryptographicHash::hash(QByteArrayLiteral("alice"), QCryptographicHash::Md5).toHex());
	const QString connectionName = QStringLiteral("wmd_fixture_emoji_text");
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(path);
		ASSERT_TRUE(database.open());
		QSqlQuery message(database);
		message.prepare(QStringLiteral("UPDATE %1 SET message_content = ?, compress_content = NULL, "
			"WCDB_CT_message_content = 0 WHERE local_id = 2").arg(table));
		const QString text = QStringLiteral("<rich> ") + QString(5000, QLatin1Char('a')) + QStringLiteral(" [微笑]");
		message.addBindValue(text);
		ASSERT_TRUE(message.exec()) << message.lastError().text().toStdString();
		database.close();
	}
	QSqlDatabase::removeDatabase(connectionName);
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	request.includeKeywords = true;
	request.includeEmojis = true;
	request.keywordLimit = 10;
	request.emojiLimit = 10;
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_TRUE(report.keywordsAvailable);
	EXPECT_TRUE(report.emojisAvailable);
	EXPECT_TRUE(HasKeyword(report, QStringLiteral("hello")));
	EXPECT_FALSE(HasKeyword(report, QStringLiteral("微笑")));
	EXPECT_FALSE(HasKeyword(report, QStringLiteral("旺柴")));
	EXPECT_FALSE(HasKeyword(report, QStringLiteral("blush")));
	const JViewAnalyticsEmoji *smile = FindEmoji(report, QStringLiteral("[微笑]"));
	ASSERT_NE(smile, nullptr);
	EXPECT_EQ(smile->count, 2);
	manager->closeDatabase();
}

namespace
{
QString FixtureMessageTable(const QString &talker)
{
	const QByteArray digest = QCryptographicHash::hash(talker.toUtf8(), QCryptographicHash::Md5).toHex();
	return QStringLiteral("Msg_") + QString::fromLatin1(digest);
}

bool AttachSenderMap(const QString &path, const QList<QPair<int, QString>> &rows, const QString &table)
{
	const QString connectionName = QStringLiteral("wmd_fixture_sender_map");
	bool ok = false;
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(path);
		if (database.open())
		{
			QSqlQuery create(database);
			ok = create.exec(QStringLiteral("CREATE TABLE wmd_sender (table_name TEXT, local_id INTEGER, user_name TEXT)"));
			for (const QPair<int, QString> &row : rows)
			{
				if (!ok)
					break;
				QSqlQuery insert(database);
				insert.prepare(QStringLiteral("INSERT INTO wmd_sender (table_name, local_id, user_name) VALUES (?, ?, ?)"));
				insert.addBindValue(table);
				insert.addBindValue(row.first);
				insert.addBindValue(row.second);
				ok = insert.exec();
			}
			database.close();
		}
	}
	QSqlDatabase::removeDatabase(connectionName);
	return ok;
}
}

TEST(ViewAnalytics, MissingSenderMapMarksSentUnavailable)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-v4map-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QDir base(directory.path());
	const QString accountDirectory = JViewFixture::SelfUserName() + QStringLiteral("/decrypted");
	ASSERT_TRUE(base.mkpath(accountDirectory));
	const QString path = JViewFixture::CreateV4Database(base.filePath(accountDirectory));
	ASSERT_FALSE(path.isEmpty());
	ASSERT_TRUE(AttachSenderMap(path,
		{{1, QStringLiteral("alice")}, {4, JViewFixture::SelfUserName()}},
		FixtureMessageTable(QStringLiteral("alice"))));
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.sent, 2);
	EXPECT_TRUE(report.sentAvailable);
	request.talker = JViewFixture::GroupTalker();
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 2);
	EXPECT_FALSE(report.sentAvailable);
	manager->closeDatabase();
}

TEST(ViewAnalytics, GlobalScopeV4SkipsMissingTables)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-v4global-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewConversation> conversations;
	ASSERT_TRUE(manager->getConversations(&conversations, &errorMessage)) << errorMessage.toStdString();
	ASSERT_FALSE(conversations.isEmpty());
	JViewAnalyticsRequest request;
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, conversations, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 7);
	EXPECT_EQ(report.sent, 2);
	EXPECT_EQ(report.conversations, 2);
	EXPECT_EQ(report.scannedTables, 2);
	EXPECT_GE(report.skippedTables, 1);
	ASSERT_FALSE(report.topConversations.isEmpty());
	EXPECT_EQ(report.topConversations.first().talker, QStringLiteral("alice"));
	EXPECT_EQ(report.topConversations.first().count, 5);
	manager->closeDatabase();
}

TEST(ViewAnalytics, TimeRangeFilterV39)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-range-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	request.fromTime = 1700000300;
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 3);
	EXPECT_EQ(report.fromTime, 1700000300);
	request.fromTime = 0;
	request.toTime = 1700000300;
	ASSERT_TRUE(manager->buildAnalytics(request, {}, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_EQ(report.total, 4);
	EXPECT_EQ(report.toTime, 1700000300);
	manager->closeDatabase();
}

TEST(ViewAnalytics, InvalidRequests)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-invalid-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest emptyTalker;
	emptyTalker.conversationScope = true;
	JViewAnalyticsReport report;
	EXPECT_FALSE(manager->buildAnalytics(emptyTalker, {}, &report, &errorMessage));
	JViewAnalyticsRequest missingTable;
	missingTable.conversationScope = true;
	missingTable.talker = QStringLiteral("ghost");
	EXPECT_FALSE(manager->buildAnalytics(missingTable, {}, &report, &errorMessage));
	JViewAnalyticsRequest noConversations;
	EXPECT_FALSE(manager->buildAnalytics(noConversations, {}, &report, &errorMessage));
	manager->closeDatabase();
}

TEST(ViewAnalytics, PreCancelledRequestFails)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-cancel-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV39Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.conversationScope = true;
	request.talker = QStringLiteral("alice");
	request.cancelToken = std::make_shared<std::atomic<bool>>(true);
	JViewAnalyticsReport report;
	EXPECT_FALSE(manager->buildAnalytics(request, {}, &report, &errorMessage));
	EXPECT_NE(errorMessage.indexOf(QStringLiteral("操作已取消")), -1);
	manager->closeDatabase();
}

TEST(ViewAnalytics, PartialFailureIsReported)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/wmd-analytics-partial-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString path = JViewFixture::CreateV4Database(directory.path());
	ASSERT_FALSE(path.isEmpty());
	const QString brokenTable = FixtureMessageTable(JViewFixture::GroupTalker());
	const QString connectionName = QStringLiteral("wmd_fixture_break_analytics");
	bool renamed = false;
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(path);
		ASSERT_TRUE(database.open());
		QSqlQuery query(database);
		renamed = query.exec(QStringLiteral("ALTER TABLE \"%1\" RENAME COLUMN local_type TO local_type_broken").arg(brokenTable));
		database.close();
	}
	QSqlDatabase::removeDatabase(connectionName);
	ASSERT_TRUE(renamed);
	const ComPtr<IJWeChatDBViewManager> manager = JTestCore::ViewManager();
	ASSERT_NE(manager, nullptr);
	JViewDatabaseInfo info;
	QString errorMessage;
	ASSERT_TRUE(manager->openDatabase(path, &info, &errorMessage)) << errorMessage.toStdString();
	QList<JViewConversation> conversations;
	ASSERT_TRUE(manager->getConversations(&conversations, &errorMessage)) << errorMessage.toStdString();
	JViewAnalyticsRequest request;
	request.includeKeywords = true;
	JViewAnalyticsReport report;
	ASSERT_TRUE(manager->buildAnalytics(request, conversations, &report, &errorMessage)) << errorMessage.toStdString();
	EXPECT_TRUE(report.partial);
	EXPECT_EQ(report.failedTables, 1u);
	EXPECT_EQ(report.scannedTables, 2u);
	EXPECT_EQ(report.total, 7);
	manager->closeDatabase();
}
