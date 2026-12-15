#include <gtest/gtest.h>

#include <QByteArray>

#include "view/parser/chatroomroster.h"
#include "viewfixture.h"

namespace
{
QByteArray RosterBuffer()
{
	return JViewFixture::RoomRosterBuffer({qMakePair(QStringLiteral("wxid_alpha"), QString()),
		qMakePair(QStringLiteral("wxid_beta"), QStringLiteral("Beta In Group")),
		qMakePair(QStringLiteral("wxid_gamma"), QString())});
}
}

TEST(JChatRoomRosterTest, ParsesMemberOrderAndNames)
{
	const QList<JChatRoomRosterEntry> roster = JParseChatRoomRoster(RosterBuffer());
	ASSERT_EQ(roster.size(), 3);
	EXPECT_EQ(roster.at(0).userName, QStringLiteral("wxid_alpha"));
	EXPECT_TRUE(roster.at(0).nickName.isEmpty());
	EXPECT_EQ(roster.at(1).userName, QStringLiteral("wxid_beta"));
	EXPECT_EQ(roster.at(1).nickName, QStringLiteral("Beta In Group"));
	EXPECT_EQ(roster.at(2).userName, QStringLiteral("wxid_gamma"));
}

TEST(JChatRoomRosterTest, KeepsEntriesUntilBufferEnds)
{
	const QByteArray buffer = RosterBuffer();
	ASSERT_GT(buffer.size(), 30);
	const QList<JChatRoomRosterEntry> roster = JParseChatRoomRoster(buffer.left(buffer.size() - 4));
	ASSERT_EQ(roster.size(), 3);
	EXPECT_EQ(roster.at(2).userName, QStringLiteral("wxid_gamma"));
}

TEST(JChatRoomRosterTest, IgnoresMissingEmptyAndInvalidBuffers)
{
	EXPECT_TRUE(JParseChatRoomRoster(QByteArray()).isEmpty());
	EXPECT_TRUE(JParseChatRoomRoster(QByteArray::fromHex("1801")).isEmpty());
	EXPECT_TRUE(JParseChatRoomRoster(QByteArray::fromHex("ffffffff")).isEmpty());
	QByteArray buffer = QByteArray::fromHex("0a0412021801");
	EXPECT_TRUE(JParseChatRoomRoster(buffer).isEmpty());
}
