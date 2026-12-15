#include <gtest/gtest.h>

#include <QList>
#include <QSet>
#include <QString>

#include "view_grouping.h"
#include "view_types.h"

namespace
{
JViewContact MakeContact(const char *userName, const char *name, JContactCategory category, bool hasChatHistory)
{
	JViewContact contact;
	contact.userName = QString::fromLatin1(userName);
	contact.name = QString::fromLatin1(name);
	contact.category = category;
	contact.hasChatHistory = hasChatHistory;
	return contact;
}

QList<JViewContact> SampleContacts()
{
	return {
		MakeContact("alice", "Alice", JContactCategory::Friend, true),
		MakeContact("bob", "Bob", JContactCategory::Friend, false),
		MakeContact("carol", "Carol", JContactCategory::Friend, true),
		MakeContact("dan", "Dan", JContactCategory::Stranger, false),
		MakeContact("gh_news", "News", JContactCategory::OfficialAccount, true),
	};
}
}

TEST(JContactGroupingTest, GroupsByCategoryAndHistory)
{
	QList<JViewContactRow> rows;
	ASSERT_TRUE(JContactGrouping::buildRows(SampleContacts(), QString(), JContactGrouping::allCategories,
		QSet<QString>(), &rows));
	ASSERT_EQ(rows.size(), 9);
	EXPECT_TRUE(rows.at(0).header);
	EXPECT_EQ(rows.at(0).category, JContactCategory::Friend);
	EXPECT_TRUE(rows.at(0).hasChatHistory);
	EXPECT_EQ(rows.at(0).count, 2);
	EXPECT_EQ(rows.at(1).contact.userName, QStringLiteral("alice"));
	EXPECT_EQ(rows.at(2).contact.userName, QStringLiteral("carol"));
	EXPECT_TRUE(rows.at(3).header);
	EXPECT_FALSE(rows.at(3).hasChatHistory);
	EXPECT_EQ(rows.at(3).count, 1);
	EXPECT_EQ(rows.at(4).contact.userName, QStringLiteral("bob"));
	EXPECT_EQ(rows.at(5).category, JContactCategory::OfficialAccount);
	EXPECT_TRUE(rows.at(5).hasChatHistory);
	EXPECT_EQ(rows.at(6).contact.userName, QStringLiteral("gh_news"));
	EXPECT_EQ(rows.at(7).category, JContactCategory::Stranger);
	EXPECT_EQ(rows.at(8).contact.userName, QStringLiteral("dan"));
}

TEST(JContactGroupingTest, FiltersByCategory)
{
	QList<JViewContactRow> rows;
	ASSERT_TRUE(JContactGrouping::buildRows(SampleContacts(), QString(),
		static_cast<std::int32_t>(JContactCategory::Friend), QSet<QString>(), &rows));
	ASSERT_EQ(rows.size(), 5);
	for (const JViewContactRow &row : rows)
		EXPECT_EQ(row.category, JContactCategory::Friend);
}

TEST(JContactGroupingTest, MatchesQueryAgainstUserNamesAndRemarks)
{
	QList<JViewContact> contacts = SampleContacts();
	contacts[0].remark = QStringLiteral("Partner");
	QList<JViewContactRow> rows;
	ASSERT_TRUE(JContactGrouping::buildRows(contacts, QStringLiteral("partner"), JContactGrouping::allCategories,
		QSet<QString>(), &rows));
	ASSERT_EQ(rows.size(), 2);
	EXPECT_TRUE(rows.at(0).header);
	EXPECT_EQ(rows.at(0).count, 1);
	EXPECT_EQ(rows.at(1).contact.userName, QStringLiteral("alice"));
	ASSERT_TRUE(JContactGrouping::buildRows(contacts, QStringLiteral("gh_new"), JContactGrouping::allCategories,
		QSet<QString>(), &rows));
	ASSERT_EQ(rows.size(), 2);
	EXPECT_EQ(rows.at(1).contact.userName, QStringLiteral("gh_news"));
}

TEST(JContactGroupingTest, HidesContactsOfCollapsedGroups)
{
	QSet<QString> collapsed;
	collapsed.insert(JContactGrouping::groupKey(JContactCategory::Friend, true));
	QList<JViewContactRow> rows;
	ASSERT_TRUE(JContactGrouping::buildRows(SampleContacts(), QString(), JContactGrouping::allCategories, collapsed, &rows));
	ASSERT_EQ(rows.size(), 7);
	EXPECT_TRUE(rows.at(0).header);
	EXPECT_TRUE(rows.at(0).collapsed);
	EXPECT_EQ(rows.at(0).count, 2);
	EXPECT_TRUE(rows.at(1).header);
	EXPECT_EQ(rows.at(1).category, JContactCategory::Friend);
	EXPECT_FALSE(rows.at(1).hasChatHistory);
	EXPECT_EQ(rows.at(2).contact.userName, QStringLiteral("bob"));
}

TEST(JContactGroupingTest, SummarizesCategories)
{
	QList<JViewContactCategoryStat> stats;
	JContactGrouping::summarize(SampleContacts(), &stats);
	ASSERT_EQ(stats.size(), JContactGrouping::categoryOrder().size());
	std::int32_t total = 0;
	std::int32_t withHistory = 0;
	for (const JViewContactCategoryStat &stat : stats)
	{
		total += stat.total;
		withHistory += stat.withChatHistory;
		EXPECT_LE(stat.withChatHistory, stat.total);
	}
	EXPECT_EQ(total, 5);
	EXPECT_EQ(withHistory, 3);
}

TEST(JContactGroupingTest, RejectsNullOutput)
{
	EXPECT_FALSE(JContactGrouping::buildRows(SampleContacts(), QString(), JContactGrouping::allCategories,
		QSet<QString>(), nullptr));
}
