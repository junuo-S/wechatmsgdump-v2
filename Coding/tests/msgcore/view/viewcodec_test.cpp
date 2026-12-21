#include <gtest/gtest.h>

#include <QByteArray>
#include <QString>

#include "junuobase/qt.h"

#include "emoji/emoji_text.h"
#include "view/codec/appmessagexml.h"
#include "view/codec/messagebodydecoder.h"
#include "view/codec/payloaddecoder.h"
#include "view/common/messageclassifier.h"
#include "viewfixture.h"

TEST(JViewCodecTest, ParsesAppMessageFields)
{
	const QString xml = QStringLiteral("<msg><appmsg><title>Title A</title><des>Desc A</des><type>5</type>"
		"<url>https://example.com/x</url><sourcedisplayname>Source</sourcedisplayname></appmsg></msg>");
	EXPECT_EQ(JAppMessageXml::field(xml, QStringLiteral("title")), QStringLiteral("Title A"));
	EXPECT_EQ(JAppMessageXml::field(xml, QStringLiteral("des")), QStringLiteral("Desc A"));
	EXPECT_EQ(JAppMessageXml::field(xml, QStringLiteral("url")), QStringLiteral("https://example.com/x"));
	EXPECT_EQ(JAppMessageXml::field(xml, QStringLiteral("type")), QStringLiteral("5"));
}

TEST(JViewCodecTest, ParsesAttributesAndCdata)
{
	const QString xml = QStringLiteral("<msg><img aeskey=\"key1\" cdnthumbwidth=\"120\" /><title><![CDATA[a & b]]></title></msg>");
	EXPECT_EQ(JAppMessageXml::attribute(xml, QStringLiteral("img"), QStringLiteral("aeskey")), QStringLiteral("key1"));
	EXPECT_EQ(JAppMessageXml::attribute(xml, QStringLiteral("img"), QStringLiteral("cdnthumbwidth")), QStringLiteral("120"));
	EXPECT_EQ(JAppMessageXml::field(xml, QStringLiteral("title")), QStringLiteral("a & b"));
}

TEST(JViewCodecTest, DecodesEntities)
{
	EXPECT_EQ(JAppMessageXml::decodeEntities(QStringLiteral("&lt;tag&gt;&amp;&quot;q&quot;&#39;&#x4e2d;")), QStringLiteral("<tag>&\"q\"'中"));
}

TEST(JViewCodecTest, DecodesEntitiesOnce)
{
	EXPECT_EQ(JAppMessageXml::decodeEntities(QStringLiteral("&amp;#60;")), QStringLiteral("&#60;"));
	EXPECT_EQ(JAppMessageXml::decodeEntities(QStringLiteral("&amp;lt;")), QStringLiteral("&lt;"));
	EXPECT_EQ(JAppMessageXml::decodeEntities(QStringLiteral("&#x1F600;")), QStringLiteral("😀"));
	EXPECT_EQ(JAppMessageXml::decodeEntities(QStringLiteral("&unknown;")), QStringLiteral("&unknown;"));
	EXPECT_EQ(JAppMessageXml::decodeEntities(QStringLiteral("&unterminated")), QStringLiteral("&unterminated"));
}

TEST(JViewCodecTest, KeepsCdataContentLiteral)
{
	const QString xml = QStringLiteral("<msg><title><![CDATA[Tom &amp; Jerry &lt;tag&gt;]]></title></msg>");
	EXPECT_EQ(JAppMessageXml::field(xml, QStringLiteral("title")), QStringLiteral("Tom &amp; Jerry &lt;tag&gt;"));
	EXPECT_EQ(JAppMessageXml::rawField(xml, QStringLiteral("title")), QStringLiteral("Tom &amp; Jerry &lt;tag&gt;"));
}

TEST(JViewCodecTest, ScansProtobufFields)
{
	QByteArray data;
	data.append(static_cast<char>(0x0A));
	data.append(static_cast<char>(5));
	data.append("alice", 5);
	data.append(static_cast<char>(0x10));
	data.append(static_cast<char>(7));
	const QVector<junuo::qt::codec::ProtoField> fields = junuo::qt::codec::ScanProtoFields(data);
	ASSERT_EQ(fields.size(), 2);
	EXPECT_EQ(fields.at(0).field, 1);
	EXPECT_EQ(fields.at(0).bytes, QByteArray("alice"));
	EXPECT_EQ(fields.at(1).field, 2);
	EXPECT_EQ(fields.at(1).varint, 7u);
	junuo::qt::codec::ProtoBytes extra;
	extra.parse(data);
	EXPECT_EQ(extra.value(1), QStringLiteral("alice"));
	EXPECT_EQ(extra.varint(2), 7u);
	EXPECT_FALSE(extra.isEmpty());
}

TEST(JViewCodecTest, DecodesV3CompressedContent)
{
	QString errorMessage;
	const QString body = QStringLiteral("<msg><appmsg><title>T</title></appmsg></msg>");
	const QByteArray compressed = JViewFixture::Lz4Compress(body.toUtf8());
	ASSERT_FALSE(compressed.isEmpty());
	EXPECT_EQ(JPayloadDecoder::decodeV3(QString(), compressed, &errorMessage), body);
	EXPECT_EQ(JPayloadDecoder::decodeV3(QStringLiteral("plain"), QByteArray(), &errorMessage), QStringLiteral("plain"));
}

TEST(JViewCodecTest, DecodesV4CompressedContent)
{
	QString errorMessage;
	const QString body = QStringLiteral("<msg><appmsg><title>T4</title></appmsg></msg>");
	const QByteArray compressed = JViewFixture::ZstdCompress(body.toUtf8());
	ASSERT_FALSE(compressed.isEmpty());
	EXPECT_EQ(JPayloadDecoder::decodeV4(QVariant(compressed), QVariant(), 4, &errorMessage), body);
	EXPECT_EQ(JPayloadDecoder::decodeV4(QVariant(compressed), QVariant(), 0, &errorMessage), body);
	EXPECT_EQ(JPayloadDecoder::decodeV4(QVariant(QStringLiteral("text body")), QVariant(), 0, &errorMessage),
		QStringLiteral("text body"));
}

TEST(JViewCodecTest, ClassifiesRawTypes)
{
	EXPECT_EQ(JMessageClassifier::classify(1, 0), JMessageType::Text);
	EXPECT_EQ(JMessageClassifier::classify(3, 0), JMessageType::Image);
	EXPECT_EQ(JMessageClassifier::classify(34, 0), JMessageType::Voice);
	EXPECT_EQ(JMessageClassifier::classify(43, 0), JMessageType::Video);
	EXPECT_EQ(JMessageClassifier::classify(47, 0), JMessageType::Sticker);
	EXPECT_EQ(JMessageClassifier::classify(49, 5), JMessageType::Link);
	EXPECT_EQ(JMessageClassifier::classify(49, 6), JMessageType::File);
	EXPECT_EQ(JMessageClassifier::classify(49, 57), JMessageType::Quote);
	EXPECT_EQ(JMessageClassifier::classify(49, 2000), JMessageType::Transfer);
	EXPECT_EQ(JMessageClassifier::classify(10000, 4), JMessageType::Pat);
	EXPECT_EQ(JMessageClassifier::classify(10000, 0), JMessageType::SystemNotice);
	EXPECT_TRUE(JMessageClassifier::isGroupTalker(QStringLiteral("team@chatroom")));
	EXPECT_TRUE(JMessageClassifier::isSystemTalker(QStringLiteral("filehelper")));
	EXPECT_EQ(JMessageClassifier::conversationType(QStringLiteral("gh_abc")), JConversationType::Official);
}

TEST(JViewCodecTest, FormatsText)
{
	EXPECT_EQ(junuo::qt::text::Truncate(QStringLiteral("abcdef"), 3), QStringLiteral("abc…"));
	EXPECT_EQ(junuo::qt::text::FormatDuration(90000), QStringLiteral("1′30″"));
	EXPECT_FALSE(junuo::qt::text::FormatFileSize(2048).isEmpty());
}

TEST(JViewCodecTest, StripsWxidSenderPrefixFromGroupText)
{
	JMessageBodyInput input;
	input.rawType = 1;
	input.payload = QStringLiteral("wxid_abc123:\nhello there");
	input.isGroup = true;
	input.senderUserName = QStringLiteral("wxid_abc123");
	JViewContent content;
	EXPECT_EQ(JMessageBodyDecoder::decode(input, &content), JMessageType::Text);
	EXPECT_EQ(content.text, QStringLiteral("hello there"));
}

TEST(JViewCodecTest, StripsCustomAccountSenderPrefixFromGroupText)
{
	JMessageBodyInput input;
	input.rawType = 1;
	input.payload = QStringLiteral("alice01:\nhello group");
	input.isGroup = true;
	input.senderUserName = QStringLiteral("alice01");
	JViewContent content;
	EXPECT_EQ(JMessageBodyDecoder::decode(input, &content), JMessageType::Text);
	EXPECT_EQ(content.text, QStringLiteral("hello group"));
}

TEST(JViewCodecTest, KeepsUnrelatedColonText)
{
	JMessageBodyInput input;
	input.rawType = 1;
	input.payload = QStringLiteral("note:\nkeep this line");
	input.isGroup = true;
	input.senderUserName = QStringLiteral("alice01");
	JViewContent content;
	JMessageBodyDecoder::decode(input, &content);
	EXPECT_EQ(content.text, QStringLiteral("note:\nkeep this line"));
}

TEST(JViewCodecTest, StripsSenderPrefixFromQuotedContent)
{
	const QString xml = QStringLiteral("<msg><appmsg><title>reply body</title><type>57</type>"
		"<refermsg><displayname>Alice</displayname><content>alice01:\nquoted body</content></refermsg>"
		"</appmsg></msg>");
	JMessageBodyInput input;
	input.rawType = 49;
	input.rawSubType = 57;
	input.payload = xml;
	input.isGroup = true;
	input.senderUserName = QStringLiteral("alice01");
	JViewContent content;
	EXPECT_EQ(JMessageBodyDecoder::decode(input, &content), JMessageType::Quote);
	EXPECT_EQ(content.title, QStringLiteral("reply body"));
	EXPECT_EQ(content.quoteSender, QStringLiteral("Alice"));
	EXPECT_EQ(content.quoteText, QStringLiteral("quoted body"));
}

TEST(JViewCodecTest, DecodesQuotedFieldsOneLayer)
{
	const QString xml = QStringLiteral("<msg><appmsg><title>reply body</title><type>57</type>"
		"<refermsg><displayname>Alice &amp; Bob</displayname><content>Tom &amp; Jerry</content></refermsg>"
		"</appmsg></msg>");
	JMessageBodyInput input;
	input.rawType = 49;
	input.rawSubType = 57;
	input.payload = xml;
	input.senderUserName = QStringLiteral("alice01");
	JViewContent content;
	EXPECT_EQ(JMessageBodyDecoder::decode(input, &content), JMessageType::Quote);
	EXPECT_EQ(content.quoteSender, QStringLiteral("Alice & Bob"));
	EXPECT_EQ(content.quoteText, QStringLiteral("Tom & Jerry"));
}

TEST(JViewCodecTest, DecodesEmojiTextSegments)
{
	const JEmojiAsset *asset = JEmojiCatalog::instance().find(QStringLiteral("[Blush]"));
	ASSERT_NE(asset, nullptr);
	JMessageBodyInput input;
	input.rawType = 1;
	input.payload = QStringLiteral("morning [Blush]!");
	JViewContent content;
	ASSERT_EQ(JMessageBodyDecoder::decode(input, &content), JMessageType::Text);
	EXPECT_EQ(content.text, QStringLiteral("morning [Blush]!"));
	ASSERT_EQ(content.textSegments.size(), 3);
	EXPECT_FALSE(content.textSegments.at(0).isEmoji());
	EXPECT_EQ(content.textSegments.at(0).text, QStringLiteral("morning "));
	EXPECT_TRUE(content.textSegments.at(1).isEmoji());
	EXPECT_EQ(content.textSegments.at(1).text, QStringLiteral("[Blush]"));
	EXPECT_EQ(content.textSegments.at(1).id, asset->id);
	EXPECT_EQ(content.textSegments.at(1).asset, asset->asset);
	EXPECT_FALSE(content.textSegments.at(2).isEmoji());
	EXPECT_EQ(content.textSegments.at(2).text, QStringLiteral("!"));
}

TEST(JViewCodecTest, DecodesEmojiQuoteSegments)
{
	const QString xml = QStringLiteral("<msg><appmsg><title>reply body</title><type>57</type>"
		"<refermsg><displayname>Alice</displayname><content>alice01:\nquoted [Blush]</content></refermsg>"
		"</appmsg></msg>");
	JMessageBodyInput input;
	input.rawType = 49;
	input.rawSubType = 57;
	input.payload = xml;
	input.isGroup = true;
	input.senderUserName = QStringLiteral("alice01");
	JViewContent content;
	ASSERT_EQ(JMessageBodyDecoder::decode(input, &content), JMessageType::Quote);
	EXPECT_EQ(content.quoteText, QStringLiteral("quoted [Blush]"));
	ASSERT_EQ(content.quoteSegments.size(), 2);
	EXPECT_FALSE(content.quoteSegments.at(0).isEmoji());
	EXPECT_EQ(content.quoteSegments.at(0).text, QStringLiteral("quoted "));
	EXPECT_TRUE(content.quoteSegments.at(1).isEmoji());
	EXPECT_EQ(content.quoteSegments.at(1).text, QStringLiteral("[Blush]"));
}
