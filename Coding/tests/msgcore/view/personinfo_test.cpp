#include <gtest/gtest.h>

#include <QString>

#include "view_personinfo.h"

namespace
{
JViewContact MakeContact(const QString &userName, const QString &name, const QString &remark = QString(), const QString &alias = QString())
{
	JViewContact contact;
	contact.userName = userName;
	contact.name = name;
	contact.remark = remark;
	contact.alias = alias;
	contact.category = JContactCategory::Friend;
	return contact;
}
}

TEST(JPersonInfoBuilderTest, RemarkWinsOverEveryOtherName)
{
	const JViewContact contact = MakeContact(QStringLiteral("wxid_visitor"), QStringLiteral("nick"), QStringLiteral("remark"), QStringLiteral("alias_visitor"));
	const JViewPersonInfo info = JPersonInfoBuilder::build(QStringLiteral("wxid_visitor"), contact, QStringLiteral("member"), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("remark"));
	EXPECT_EQ(info.remark, QStringLiteral("remark"));
	EXPECT_EQ(info.nickName, QStringLiteral("nick"));
	EXPECT_EQ(info.alias, QStringLiteral("alias_visitor"));
	EXPECT_TRUE(info.known);
	EXPECT_EQ(info.category, JContactCategory::Friend);
}

TEST(JPersonInfoBuilderTest, NickNameWinsOverFallbackName)
{
	const JViewContact contact = MakeContact(QStringLiteral("wxid_visitor"), QStringLiteral("nick"));
	const JViewPersonInfo info = JPersonInfoBuilder::build(QStringLiteral("wxid_visitor"), contact, QStringLiteral("member"), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("nick"));
}

TEST(JPersonInfoBuilderTest, FallbackNameCoversAccountsMissingFromContacts)
{
	const JViewPersonInfo info = JPersonInfoBuilder::build(QStringLiteral("wxid_member"), JViewContact(), QStringLiteral("member"), false, true);
	EXPECT_EQ(info.displayName, QStringLiteral("member"));
	EXPECT_EQ(info.userName, QStringLiteral("wxid_member"));
	EXPECT_FALSE(info.known);
	EXPECT_TRUE(info.hasChatHistory);
	EXPECT_EQ(info.category, JContactCategory::Unknown);
}

TEST(JPersonInfoBuilderTest, AliasIsUsedWhenNoNameIsKnown)
{
	const JViewContact contact = MakeContact(QStringLiteral("wxid_visitor"), QString(), QString(), QStringLiteral("alias_visitor"));
	const JViewPersonInfo info = JPersonInfoBuilder::build(QStringLiteral("wxid_visitor"), contact, QString(), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("alias_visitor"));
}

TEST(JPersonInfoBuilderTest, AccountIdIsTheLastResortName)
{
	const JViewPersonInfo info = JPersonInfoBuilder::build(QStringLiteral("wxid_visitor"), JViewContact(), QString(), false, false);
	EXPECT_EQ(info.displayName, QStringLiteral("wxid_visitor"));
	EXPECT_EQ(info.userName, QStringLiteral("wxid_visitor"));
}

TEST(JPersonInfoBuilderTest, ContactFlagKeepsChatHistoryWithoutConversation)
{
	JViewContact contact = MakeContact(QStringLiteral("wxid_visitor"), QStringLiteral("nick"));
	contact.hasChatHistory = true;
	const JViewPersonInfo info = JPersonInfoBuilder::build(QStringLiteral("wxid_visitor"), contact, QString(), false, false);
	EXPECT_TRUE(info.hasChatHistory);
}

TEST(JPersonInfoBuilderTest, SelfIdentityKeepsAccountAndDisplayName)
{
	JViewContact contact = MakeContact(QStringLiteral("wxid_owner"), QStringLiteral("owner"));
	contact.category = JContactCategory::Unknown;
	const JViewPersonInfo info = JPersonInfoBuilder::build(QStringLiteral("wxid_owner"), contact, QStringLiteral("owner"), true, false);
	EXPECT_TRUE(info.isSelf);
	EXPECT_EQ(info.userName, QStringLiteral("wxid_owner"));
	EXPECT_EQ(info.displayName, QStringLiteral("owner"));
}
