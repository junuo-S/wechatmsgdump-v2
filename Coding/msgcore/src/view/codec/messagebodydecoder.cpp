#include "view/codec/messagebodydecoder.h"

#include "view/codec/appmessagexml.h"
#include "view/common/messageclassifier.h"
#include "view/common/textutil.h"

static bool LooksLikeXml(const QString &payload)
{
	const QString trimmed = payload.trimmed();
	return trimmed.startsWith(QLatin1Char('<'));
}

static void FillMedia(JViewContent *content, const QString &unavailableReason)
{
	content->unavailableReason = unavailableReason;
	content->encrypted = true;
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

static void FillAppMessage(const QString &payload, JMessageType type, JViewContent *content)
{
	const QString title = JAppMessageXml::field(payload, QStringLiteral("title"));
	const QString description = JAppMessageXml::field(payload, QStringLiteral("des"));
	const QString url = JAppMessageXml::field(payload, QStringLiteral("url"));
	content->title = title;
	content->description = description;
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
		const QString refer = JAppMessageXml::field(payload, QStringLiteral("refermsg"));
		content->quoteSender = JAppMessageXml::field(refer, QStringLiteral("displayname"));
		content->quoteText = JAppMessageXml::plainText(JAppMessageXml::field(refer, QStringLiteral("content")));
		break;
	}
	case JMessageType::MergedForward:
		content->itemCount = payload.count(QStringLiteral("<dataitem"));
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
	JMessageType type = JMessageClassifier::classify(input.rawType, input.rawSubType);
	if (input.rawType == 49 && LooksLikeXml(input.payload))
	{
		const std::uint32_t xmlType = JAppMessageXml::field(input.payload, QStringLiteral("type")).toUInt();
		if (xmlType > 0)
			type = JMessageClassifier::classify(49, xmlType);
		else
			type = JMessageClassifier::classify(49, mapPackedSubType(input.rawSubType));
	}
	switch (type)
	{
	case JMessageType::Text:
		content->text = input.payload;
		break;
	case JMessageType::Image:
		content->width = JAppMessageXml::attribute(input.payload, QStringLiteral("img"), QStringLiteral("cdnthumbwidth")).toInt();
		content->height = JAppMessageXml::attribute(input.payload, QStringLiteral("img"), QStringLiteral("cdnthumbheight")).toInt();
		FillMedia(content, QStringLiteral("图片已加密，需原始文件才能显示"));
		break;
	case JMessageType::Voice:
		content->durationMs = JAppMessageXml::attribute(input.payload, QStringLiteral("voicemsg"), QStringLiteral("voicelength")).toLongLong();
		FillMedia(content, QStringLiteral("语音数据未包含在本库"));
		break;
	case JMessageType::Video:
		content->durationMs = JAppMessageXml::attribute(input.payload, QStringLiteral("videomsg"), QStringLiteral("playlength")).toLongLong() * 1000;
		FillMedia(content, QStringLiteral("视频数据未包含在本库"));
		break;
	case JMessageType::Sticker:
		FillMedia(content, QStringLiteral("表情数据未包含在本库"));
		break;
	case JMessageType::Location:
		FillLocation(input.payload, content);
		break;
	case JMessageType::ContactCard:
		FillContactCard(input.payload, content);
		break;
	case JMessageType::Call:
		content->text = input.payload.isEmpty() ? QStringLiteral("[通话]") : input.payload;
		break;
	case JMessageType::SystemNotice:
	case JMessageType::Pat:
		content->text = LooksLikeXml(input.payload) ? JAppMessageXml::plainText(input.payload) : input.payload;
		if (content->text.isEmpty() && LooksLikeXml(input.payload))
			content->text = input.payload;
		break;
	case JMessageType::Unknown:
		content->label = QStringLiteral("类型 %1").arg(input.rawType);
		if (!LooksLikeXml(input.payload))
			content->text = JTextUtil::truncate(input.payload, 4000);
		break;
	default:
		FillAppMessage(input.payload, type, content);
		break;
	}
	return type;
}
