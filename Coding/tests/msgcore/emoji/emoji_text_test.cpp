#include <gtest/gtest.h>

#include <QFile>

#include "emoji/emoji_text.h"

namespace
{
QString smile()
{
	return QString::fromUtf8("[\xE5\xBE\xAE\xE7\xAC\x91]");
}
}

TEST(EmojiText, CatalogLoadsWeChatAssets)
{
	ASSERT_EQ(JEmojiCatalog::instance().size(), 150);
	EXPECT_TRUE(JEmojiCatalog::instance().error().isEmpty());
	const JEmojiAsset *asset = JEmojiCatalog::instance().find(smile());
	ASSERT_NE(asset, nullptr);
	EXPECT_EQ(asset->id, QStringLiteral("wechat.classic.001"));
	EXPECT_EQ(asset->asset, QStringLiteral("qrc:/emoji/wechat/classic/001.png"));
	EXPECT_TRUE(QFile::exists(QStringLiteral(":/emoji/wechat/classic/001.png")));
}

TEST(EmojiText, LookupIsAsciiCaseInsensitive)
{
	const JEmojiAsset *modern = JEmojiCatalog::instance().find(QStringLiteral("[Blush]"));
	ASSERT_NE(modern, nullptr);
	EXPECT_EQ(modern->id, QStringLiteral("wechat.modern.2013"));
	const JEmojiAsset *folded = JEmojiCatalog::instance().find(QStringLiteral("[bLuSh]"));
	ASSERT_NE(folded, nullptr);
	EXPECT_EQ(folded->id, modern->id);
}

TEST(EmojiText, RejectsIncompleteOrUnknownAliases)
{
	EXPECT_EQ(JEmojiCatalog::instance().find(QStringLiteral("[unknown]")), nullptr);
	EXPECT_EQ(JEmojiCatalog::instance().find(QStringLiteral("[\xE5\xBE\xAE\xE7\xAC\x91")), nullptr);
	EXPECT_EQ(JEmojiCatalog::instance().find(QStringLiteral("smile")), nullptr);
	EXPECT_EQ(JEmojiCatalog::instance().find(QStringLiteral("[]")), nullptr);
}

TEST(EmojiText, PreservesRawTextAndSpelling)
{
	const QString raw = QStringLiteral("\xE5\x89\x8D") + smile()
	    + QString::fromUtf8("\r\n[bLuSh]\xEF\xBC\x81")
	    + QString::fromUtf8("\xE6\x9C\xAA\xE7\x9F\xA5[not-emote]\xE5\x90\x8E");
	const QList<JEmojiSegment> segments = JEmojiText::split(raw);
	QString rebuilt;
	int emojiCount = 0;
	for (const JEmojiSegment &segment : segments)
	{
		rebuilt += segment.text;
		if (segment.isEmoji())
		{
			++emojiCount;
			EXPECT_FALSE(segment.id.isEmpty());
			EXPECT_TRUE(segment.asset.startsWith(QStringLiteral("qrc:/")));
			EXPECT_TRUE(QFile::exists(QStringLiteral(":/") + segment.asset.mid(5)));
		}
	}
	EXPECT_EQ(rebuilt, raw);
	EXPECT_EQ(emojiCount, 2);
	ASSERT_GT(segments.size(), 3);
	EXPECT_EQ(segments.at(1).text, smile());
	EXPECT_EQ(segments.at(3).text, QStringLiteral("[bLuSh]"));
	EXPECT_EQ(segments.at(3).id, QStringLiteral("wechat.modern.2013"));
	EXPECT_EQ(segments.last().text,
	    QString::fromUtf8("\xEF\xBC\x81\xE6\x9C\xAA\xE7\x9F\xA5[not-emote]\xE5\x90\x8E"));
}

TEST(EmojiText, SplitsAdjacentEmojiIndividually)
{
	const QString raw = QStringLiteral("[Blush]") + smile() + QStringLiteral("[BLUSH]");
	const QList<JEmojiSegment> segments = JEmojiText::split(raw);
	ASSERT_EQ(segments.size(), 3);
	EXPECT_TRUE(segments.at(0).isEmoji());
	EXPECT_TRUE(segments.at(1).isEmoji());
	EXPECT_TRUE(segments.at(2).isEmoji());
	EXPECT_EQ(segments.at(0).id, QStringLiteral("wechat.modern.2013"));
	EXPECT_EQ(segments.at(1).id, QStringLiteral("wechat.classic.001"));
	EXPECT_EQ(segments.at(2).id, QStringLiteral("wechat.modern.2013"));
}
