#include <gtest/gtest.h>

#include <QString>

#include "../support/coreaccess.h"

static JViewContact MakeContact(const QString &userName, const QString &name, const QString &remark, const QString &alias)
{
	JViewContact contact;
	contact.userName = userName;
	contact.name = name;
	contact.remark = remark;
	contact.alias = alias;
	contact.category = JContactCategory::Friend;
	return contact;
}

class JViewPersonPresenterTest : public testing::Test
{
protected:
	void SetUp() override
	{
		m_presenter = JTestCore::ViewPresenter();
		ASSERT_NE(m_presenter, nullptr);
	}

	JViewPersonInfo Describe(const QString &userName, const JViewContact &contact, const QString &fallbackName, bool isSelf, bool hasChatHistory)
	{
		return m_presenter->describePerson(userName, contact, fallbackName, isSelf, hasChatHistory);
	}

	ComPtr<IJViewPresenter> m_presenter;
};

TEST_F(JViewPersonPresenterTest, RemarkWinsOverEveryOtherName)
{
	const JViewContact contact = MakeContact(QStringLiteral("wxid_guest"), QStringLiteral("nick"), QStringLiteral("remark"), QStringLiteral("alias_visitor"));
	const JViewPersonInfo info = Describe(QStringLiteral("wxid_guest"), contact, QStringLiteral("member"), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("remark"));
	EXPECT_EQ(info.remark, QStringLiteral("remark"));
	EXPECT_EQ(info.nickName, QStringLiteral("nick"));
	EXPECT_EQ(info.alias, QStringLiteral("alias_visitor"));
	EXPECT_TRUE(info.known);
	EXPECT_EQ(info.category, JContactCategory::Friend);
}

TEST_F(JViewPersonPresenterTest, NickNameWinsOverFallbackName)
{
	const JViewContact contact = MakeContact(QStringLiteral("wxid_guest"), QStringLiteral("nick"), QString(), QString());
	const JViewPersonInfo info = Describe(QStringLiteral("wxid_guest"), contact, QStringLiteral("member"), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("nick"));
}

TEST_F(JViewPersonPresenterTest, FallbackNameCoversAccountsMissingFromContacts)
{
	const JViewPersonInfo info = Describe(QStringLiteral("wxid_peer"), JViewContact(), QStringLiteral("member"), false, true);
	EXPECT_EQ(info.displayName, QStringLiteral("member"));
	EXPECT_EQ(info.userName, QStringLiteral("wxid_peer"));
	EXPECT_FALSE(info.known);
	EXPECT_TRUE(info.hasChatHistory);
	EXPECT_EQ(info.category, JContactCategory::Unknown);
}

TEST_F(JViewPersonPresenterTest, AliasIsUsedWhenNoNameIsKnown)
{
	const JViewContact contact = MakeContact(QStringLiteral("wxid_guest"), QString(), QString(), QStringLiteral("alias_visitor"));
	const JViewPersonInfo info = Describe(QStringLiteral("wxid_guest"), contact, QString(), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("alias_visitor"));
}

TEST_F(JViewPersonPresenterTest, AccountIdIsTheLastResortName)
{
	const JViewPersonInfo info = Describe(QStringLiteral("wxid_guest"), JViewContact(), QString(), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("wxid_guest"));
	EXPECT_EQ(info.userName, QStringLiteral("wxid_guest"));
}

TEST_F(JViewPersonPresenterTest, ContactFlagKeepsChatHistoryWithoutConversation)
{
	JViewContact contact = MakeContact(QStringLiteral("wxid_guest"), QStringLiteral("nick"), QString(), QString());
	contact.hasChatHistory = true;
	const JViewPersonInfo info = Describe(QStringLiteral("wxid_guest"), contact, QString(), false, false);
	EXPECT_TRUE(info.hasChatHistory);
}

TEST_F(JViewPersonPresenterTest, SelfIdentityKeepsAccountAndDisplayName)
{
	JViewContact contact = MakeContact(QStringLiteral("wxid_owner"), QStringLiteral("owner"), QString(), QString());
	contact.category = JContactCategory::Unknown;
	const JViewPersonInfo info = Describe(QStringLiteral("wxid_owner"), contact, QStringLiteral("owner"), true, false);
	EXPECT_TRUE(info.isSelf);
	EXPECT_EQ(info.userName, QStringLiteral("wxid_owner"));
	EXPECT_EQ(info.displayName, QStringLiteral("owner"));
}
