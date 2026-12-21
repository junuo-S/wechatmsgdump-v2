#include <gtest/gtest.h>

#include <QList>
#include <QSet>
#include <QString>

#include "../support/coreaccess.h"
#include "core_types.h"

static JViewContact MakeContact(const char *userName, const char *name, JContactCategory category, bool hasChatHistory)
{
	JViewContact contact;
	contact.userName = QString::fromLatin1(userName);
	contact.name = QString::fromLatin1(name);
	contact.category = category;
	contact.hasChatHistory = hasChatHistory;
	return contact;
}

static QList<JViewContact> SampleContacts()
{
	return {
		MakeContact("alice", "Alice", JContactCategory::Friend, true),
		MakeContact("bob", "Bob", JContactCategory::Friend, false),
		MakeContact("carol", "Carol", JContactCategory::Friend, true),
		MakeContact("dan", "Dan", JContactCategory::Stranger, false),
		MakeContact("gh_news", "News", JContactCategory::OfficialAccount, true),
	};
}

class JViewContactGroupingTest : public testing::Test
{
protected:
	void SetUp() override
	{
		m_presenter = JTestCore::ViewPresenter();
		ASSERT_NE(m_presenter, nullptr);
	}

	ComPtr<IJViewPresenter> m_presenter;
};

TEST_F(JViewContactGroupingTest, GroupsByCategoryAndHistory)
{
	const QList<JViewContactRow> rows = m_presenter->buildContactRows(SampleContacts(), QString(), JViewAllContactCategories, QSet<QString>());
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

TEST_F(JViewContactGroupingTest, FiltersByCategory)
{
	const QList<JViewContactRow> rows = m_presenter->buildContactRows(SampleContacts(), {}, static_cast<std::int32_t>(JContactCategory::Friend), {});
	ASSERT_EQ(rows.size(), 5);
	for (const JViewContactRow &row : rows)
		EXPECT_EQ(row.category, JContactCategory::Friend);
}

TEST_F(JViewContactGroupingTest, MatchesQueryAgainstUserNamesAndRemarks)
{
	QList<JViewContact> contacts = SampleContacts();
	contacts[0].remark = QStringLiteral("Partner");
	const QList<JViewContactRow> rows = m_presenter->buildContactRows(contacts, QStringLiteral("partner"), JViewAllContactCategories, QSet<QString>());
	ASSERT_EQ(rows.size(), 2);
	EXPECT_TRUE(rows.at(0).header);
	EXPECT_EQ(rows.at(0).count, 1);
	EXPECT_EQ(rows.at(1).contact.userName, QStringLiteral("alice"));
	const QList<JViewContactRow> matches = m_presenter->buildContactRows(contacts, QStringLiteral("gh_new"), JViewAllContactCategories, QSet<QString>());
	ASSERT_EQ(matches.size(), 2);
	EXPECT_EQ(matches.at(1).contact.userName, QStringLiteral("gh_news"));
}

TEST_F(JViewContactGroupingTest, HidesContactsOfCollapsedGroups)
{
	QSet<QString> collapsed;
	collapsed.insert(m_presenter->makeGroupKey(JContactCategory::Friend, true));
	const QList<JViewContactRow> rows = m_presenter->buildContactRows(SampleContacts(), QString(), JViewAllContactCategories, collapsed);
	ASSERT_EQ(rows.size(), 7);
	EXPECT_TRUE(rows.at(0).header);
	EXPECT_TRUE(rows.at(0).collapsed);
	EXPECT_EQ(rows.at(0).count, 2);
	EXPECT_TRUE(rows.at(1).header);
	EXPECT_EQ(rows.at(1).category, JContactCategory::Friend);
	EXPECT_FALSE(rows.at(1).hasChatHistory);
	EXPECT_EQ(rows.at(2).contact.userName, QStringLiteral("bob"));
}

TEST_F(JViewContactGroupingTest, SummarizesCategories)
{
	const QList<JViewContactCategoryStat> stats = m_presenter->summarizeContacts(SampleContacts());
	ASSERT_EQ(stats.size(), 7);
	EXPECT_EQ(stats.first().category, JContactCategory::Friend);
	EXPECT_EQ(stats.last().category, JContactCategory::Unknown);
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

TEST_F(JViewContactGroupingTest, MakesGroupKeysPerCategoryAndHistory)
{
	EXPECT_NE(m_presenter->makeGroupKey(JContactCategory::Friend, true), m_presenter->makeGroupKey(JContactCategory::Friend, false));
	EXPECT_EQ(m_presenter->makeGroupKey(JContactCategory::Friend, true), QStringLiteral("1:1"));
}
