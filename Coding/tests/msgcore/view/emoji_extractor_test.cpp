#include <gtest/gtest.h>

#include "emoji/emoji_text.h"
#include "view/analytics/emojiextractor.h"

namespace
{
const JViewAnalyticsEmoji *findEmoji(const QList<JViewAnalyticsEmoji> &emojis, const QString &label)
{
	for (const JViewAnalyticsEmoji &emoji : emojis)
	{
		if (emoji.label == label)
			return &emoji;
	}
	return nullptr;
}
}

TEST(EmojiExtractor, CountsEmojiByCatalogIdentity)
{
	JEmojiExtractor extractor;
	extractor.feed(QStringLiteral("加油[旺柴]！加油[旺柴][微笑]"));
	const QList<JViewAnalyticsEmoji> emojis = extractor.top(20);
	const JViewAnalyticsEmoji *chai = findEmoji(emojis, QStringLiteral("[旺柴]"));
	ASSERT_NE(chai, nullptr);
	EXPECT_EQ(chai->count, 2);
	const JEmojiAsset *asset = JEmojiCatalog::instance().find(chai->label);
	ASSERT_NE(asset, nullptr);
	EXPECT_EQ(chai->emojiId, asset->id);
	EXPECT_EQ(chai->emojiAsset, asset->asset);
	const JViewAnalyticsEmoji *smile = findEmoji(emojis, QStringLiteral("[微笑]"));
	ASSERT_NE(smile, nullptr);
	EXPECT_EQ(smile->count, 1);
	EXPECT_FALSE(smile->emojiId.isEmpty());
	EXPECT_FALSE(smile->emojiAsset.isEmpty());
}

TEST(EmojiExtractor, MergesAliasSpellingsUnderFirstLabel)
{
	JEmojiExtractor extractor;
	extractor.feed(QStringLiteral("[Blush] [BLUSH] [blush]"));
	const QList<JViewAnalyticsEmoji> emojis = extractor.top(10);
	ASSERT_EQ(emojis.size(), 1);
	EXPECT_EQ(emojis.at(0).label, QStringLiteral("[Blush]"));
	EXPECT_EQ(emojis.at(0).count, 3);
	EXPECT_FALSE(emojis.at(0).emojiId.isEmpty());
}

TEST(EmojiExtractor, IgnoresPlainTextAndUnknownAliases)
{
	JEmojiExtractor extractor;
	extractor.feed(QStringLiteral("plain text [not-a-catalog-emoji]"));
	EXPECT_TRUE(extractor.top(20).isEmpty());
	EXPECT_FALSE(extractor.truncated());
	extractor.feed(QStringLiteral("[无名][微笑]"));
	const QList<JViewAnalyticsEmoji> emojis = extractor.top(20);
	ASSERT_EQ(emojis.size(), 1);
	EXPECT_EQ(emojis.at(0).label, QStringLiteral("[微笑]"));
	EXPECT_EQ(emojis.at(0).count, 1);
}

TEST(EmojiExtractor, BucketLimitKeepsCountsForKnownAliases)
{
	JEmojiExtractor extractor(2);
	extractor.feed(QStringLiteral("[旺柴] [微笑] [旺柴] [Blush]"));
	EXPECT_TRUE(extractor.truncated());
	const QList<JViewAnalyticsEmoji> emojis = extractor.top(10);
	ASSERT_EQ(emojis.size(), 2);
	const JViewAnalyticsEmoji *chai = findEmoji(emojis, QStringLiteral("[旺柴]"));
	ASSERT_NE(chai, nullptr);
	EXPECT_EQ(chai->count, 2);
	EXPECT_EQ(findEmoji(emojis, QStringLiteral("[Blush]")), nullptr);
	EXPECT_TRUE(extractor.top(0).isEmpty());
}

TEST(EmojiExtractor, AppliesLimitAfterOrderingByCount)
{
	JEmojiExtractor extractor;
	extractor.feed(QStringLiteral("[微笑] [旺柴][旺柴]"));
	const QList<JViewAnalyticsEmoji> emojis = extractor.top(1);
	ASSERT_EQ(emojis.size(), 1);
	EXPECT_EQ(emojis.at(0).label, QStringLiteral("[旺柴]"));
	EXPECT_EQ(emojis.at(0).count, 2);
}

TEST(EmojiExtractor, OrdersEqualCountsDeterministically)
{
	JEmojiExtractor extractor;
	extractor.feed(QStringLiteral("[微笑][旺柴][Blush]"));
	const QList<JViewAnalyticsEmoji> first = extractor.top(10);
	const QList<JViewAnalyticsEmoji> second = extractor.top(10);
	ASSERT_EQ(first.size(), 3);
	ASSERT_EQ(second.size(), first.size());
	for (int index = 0; index < first.size(); ++index)
	{
		EXPECT_EQ(first.at(index).emojiId, second.at(index).emojiId);
		EXPECT_EQ(first.at(index).count, second.at(index).count);
	}
}
