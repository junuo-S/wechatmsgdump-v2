#include "view/codec/messagebodydecoder.h"

#include "emoji/emoji_text.h"
#include "junuobase/qt.h"

#include "view/codec/appmessagexml.h"
#include "view/common/messageclassifier.h"

static bool LooksLikeXml(const QString &payload)
{
	const QString trimmed = payload.trimmed();
	return trimmed.startsWith(QLatin1Char('<'));
}

static QString PayloadForParsing(const QString &payload)
{
	if (LooksLikeXml(payload))
		return payload;
	const int messageIndex = payload.indexOf(QStringLiteral("<msg"));
	const int declarationIndex = payload.indexOf(QStringLiteral("<?xml"));
	int index = -1;
	if (messageIndex > 0)
		index = messageIndex;
	if (declarationIndex > 0 && (index < 0 || declarationIndex < index))
		index = declarationIndex;
	if (index > 0 && index <= 256)
		return payload.mid(index);
	return payload;
}

static QString StripSenderPrefix(const QString &text, const QString &senderUserName)
{
	if (text.isEmpty())
		return text;
	if (!senderUserName.isEmpty() && text.startsWith(senderUserName, Qt::CaseInsensitive))
	{
		const int senderColon = text.indexOf(QLatin1Char(':'), senderUserName.size());
		if (senderColon == senderUserName.size())
			return text.mid(senderColon + 1).trimmed();
	}
	if (!text.startsWith(QStringLiteral("wxid_")))
		return text;
	const int colon = text.indexOf(QLatin1Char(':'));
	if (colon <= 5 || colon > 64)
		return text;
	return text.mid(colon + 1).trimmed();
}

static bool IsGreetingNotice(const QString &text)
{
	if (text.startsWith(QStringLiteral("我通过了你的朋友验证请求")))
		return true;
	if (text.startsWith(QStringLiteral("以上是打招呼的消息")))
		return true;
	if (text.startsWith(QStringLiteral("你已添加了")))
		return true;
	return false;
}

static void FillMedia(JViewContent *content, const QString &unavailableReason)
{
	content->unavailableReason = unavailableReason;
	content->encrypted = true;
	content->placeholder = true;
}

static void FillLocation(const QString &payload, JViewContent *content)
{
	content->title = JAppMessageXml::attribute(payload, QStringLiteral("location"), QStringLiteral("poiname"));
	if (content->title.isEmpty())
		content->title = JAppMessageXml::attribute(payload, QStringLiteral("location"), QStringLiteral("label"));
	content->description = JAppMessageXml::attribute(payload, QStringLiteral("location"), QStringLiteral("label"));
	if (!LooksLikeXml(payload))
		content->text = payload;
}

static void FillContactCard(const QString &payload, JViewContent *content)
{
	content->title = JAppMessageXml::attribute(payload, QStringLiteral("msg"), QStringLiteral("nickname"));
	content->description = JAppMessageXml::attribute(payload, QStringLiteral("msg"), QStringLiteral("username"));
	if (content->title.isEmpty())
		content->title = JAppMessageXml::attribute(payload, QStringLiteral("msg"), QStringLiteral("displayname"));
}

static void FillAppMessage(const QString &payload, JMessageType type, JViewContent *content, const QString &senderUserName)
{
	const QString title = JAppMessageXml::field(payload, QStringLiteral("title"));
	const QString description = JAppMessageXml::field(payload, QStringLiteral("des"));
	const QString url = JAppMessageXml::field(payload, QStringLiteral("url"));
	content->title = junuo::qt::text::Truncate(title, 300);
	content->description = junuo::qt::text::Truncate(description, 300);
	content->url = url;
	content->sourceName = JAppMessageXml::field(payload, QStringLiteral("sourcedisplayname"));
	switch (type)
	{
	case JMessageType::File:
		content->fileName = title;
		content->fileExt = JAppMessageXml::field(payload, QStringLiteral("fileext"));
		content->fileSize = JAppMessageXml::field(payload, QStringLiteral("totallen")).toLongLong();
		break;
	case JMessageType::Quote:
	{
		QString refer = JAppMessageXml::rawField(payload, QStringLiteral("refermsg"));
		if (!refer.contains(QLatin1Char('<')))
			refer = JAppMessageXml::decodeEntities(refer);
		content->quoteSender = JAppMessageXml::field(refer, QStringLiteral("displayname"));
		content->quoteText = StripSenderPrefix(JAppMessageXml::plainText(JAppMessageXml::field(refer, QStringLiteral("content"))), senderUserName);
		break;
	}
	case JMessageType::MergedForward:
		content->itemCount = payload.count(QStringLiteral("<dataitem"));
		content->placeholder = true;
		content->unavailableReason = QStringLiteral("聊天记录内容未包含在本库");
		break;
	case JMessageType::Transfer:
		content->amount = JAppMessageXml::field(payload, QStringLiteral("feedesc"));
		content->note = JAppMessageXml::field(payload, QStringLiteral("pay_memo"));
		break;
	case JMessageType::GroupNotice:
		content->description = JAppMessageXml::field(payload, QStringLiteral("announcement"));
		break;
	default:
		break;
	}
}

std::uint32_t JMessageBodyDecoder::mapPackedSubType(std::uint32_t subType)
{
	switch (subType)
	{
	case 10:
		return 5;
	case 114:
		return 57;
	case 124:
		return 62;
	case 4000:
	case 4002:
		return 2000;
	case 12:
		return 6;
	case 66:
		return 33;
	case 72:
		return 36;
	case 38:
		return 19;
	case 16:
		return 8;
	case 6:
		return 3;
	case 8:
		return 4;
	case 102:
		return 51;
	case 106:
		return 53;
	default:
		return subType;
	}
}

JMessageType JMessageBodyDecoder::decode(const JMessageBodyInput &input, JViewContent *content)
{
	if (content == nullptr)
		return JMessageType::Unknown;
	*content = JViewContent();
	const QString payload = input.rawType == 1 ? input.payload : PayloadForParsing(input.payload);
	JMessageType type = JMessageClassifier::classify(input.rawType, input.rawSubType);
	if (input.rawType == 49 && LooksLikeXml(payload))
	{
		const std::uint32_t xmlType = JAppMessageXml::field(payload, QStringLiteral("type")).toUInt();
		if (xmlType > 0)
			type = JMessageClassifier::classify(49, xmlType);
		else
			type = JMessageClassifier::classify(49, mapPackedSubType(input.rawSubType));
	}
	switch (type)
	{
	case JMessageType::Text:
	{
		const QString text = StripSenderPrefix(payload, input.senderUserName);
		if (IsGreetingNotice(text))
		{
			type = JMessageType::SystemNotice;
			content->text = text;
		}
		else
			content->text = text;
		break;
	}
	case JMessageType::Image:
		content->width = JAppMessageXml::attribute(payload, QStringLiteral("img"), QStringLiteral("cdnthumbwidth")).toInt();
		content->height = JAppMessageXml::attribute(payload, QStringLiteral("img"), QStringLiteral("cdnthumbheight")).toInt();
		FillMedia(content, QStringLiteral("图片已加密，需原始文件才能显示"));
		break;
	case JMessageType::Voice:
		content->durationMs = JAppMessageXml::attribute(payload, QStringLiteral("voicemsg"), QStringLiteral("voicelength")).toLongLong();
		FillMedia(content, QStringLiteral("语音数据未包含在本库"));
		break;
	case JMessageType::Video:
		content->durationMs = JAppMessageXml::attribute(payload, QStringLiteral("videomsg"), QStringLiteral("playlength")).toLongLong() * 1000;
		FillMedia(content, QStringLiteral("视频数据未包含在本库"));
		break;
	case JMessageType::Sticker:
		FillMedia(content, QStringLiteral("表情数据未包含在本库"));
		break;
	case JMessageType::Location:
		FillLocation(payload, content);
		break;
	case JMessageType::ContactCard:
		FillContactCard(payload, content);
		break;
	case JMessageType::Call:
		content->text = payload.isEmpty() ? QStringLiteral("[通话]") : payload;
		break;
	case JMessageType::SystemNotice:
	case JMessageType::Pat:
		content->text = LooksLikeXml(payload) ? JAppMessageXml::plainText(payload) : payload;
		if (content->text.isEmpty() && LooksLikeXml(payload))
			content->text = payload;
		break;
	case JMessageType::Unknown:
		content->label = QStringLiteral("类型 %1").arg(input.rawType);
		if (LooksLikeXml(payload))
			FillAppMessage(payload, JMessageType::Unknown, content, input.senderUserName);
		else
			content->text = junuo::qt::text::Truncate(payload, 4000);
		break;
	default:
		FillAppMessage(payload, type, content, input.senderUserName);
		break;
	}
	content->textSegments = JEmojiText::split(content->text);
	content->quoteSegments = JEmojiText::split(content->quoteText);
	return type;
}
