#include "view/common/previewbuilder.h"

#include "junuobase/qt.h"

static QString Prefixed(const QString &prefix, const QString &value, int maxLength)
{
	if (value.isEmpty())
		return prefix;
	return prefix + QStringLiteral(" ") + junuo::qt::text::Truncate(value, maxLength);
}

QString JPreviewBuilder::singleLine(const QString &text)
{
	QString result = text;
	result.replace(QLatin1Char('\r'), QLatin1Char(' '));
	result.replace(QLatin1Char('\n'), QLatin1Char(' '));
	result.replace(QLatin1Char('\t'), QLatin1Char(' '));
	return result;
}

QString JPreviewBuilder::build(const JViewMessage &message, int maxLength)
{
	const JViewContent &content = message.content;
	switch (message.type)
	{
	case JMessageType::Text:
		if (content.text.isEmpty())
			return QStringLiteral("[空消息]");
		return junuo::qt::text::Truncate(content.text.simplified(), maxLength);
	case JMessageType::Image:
		return QStringLiteral("[图片]");
	case JMessageType::Voice:
		return QStringLiteral("[语音]");
	case JMessageType::Video:
		return QStringLiteral("[视频]");
	case JMessageType::Sticker:
		return QStringLiteral("[表情]");
	case JMessageType::Location:
		return Prefixed(QStringLiteral("[位置]"), content.title, maxLength);
	case JMessageType::ContactCard:
		return Prefixed(QStringLiteral("[名片]"), content.title, maxLength);
	case JMessageType::Call:
		return QStringLiteral("[通话]");
	case JMessageType::SystemNotice:
		return junuo::qt::text::Truncate(content.text.simplified(), maxLength);
	case JMessageType::Pat:
		return QStringLiteral("[拍一拍]");
	case JMessageType::File:
		return Prefixed(QStringLiteral("[文件]"), content.fileName.isEmpty() ? content.title : content.fileName, maxLength);
	case JMessageType::Link:
		return Prefixed(QStringLiteral("[链接]"), content.title, maxLength);
	case JMessageType::MiniProgram:
		return Prefixed(QStringLiteral("[小程序]"), content.title, maxLength);
	case JMessageType::MergedForward:
		return Prefixed(QStringLiteral("[聊天记录]"), content.title, maxLength);
	case JMessageType::Quote:
		if (!content.quoteText.isEmpty())
			return QStringLiteral("[引用] ") + junuo::qt::text::Truncate(content.quoteText.simplified(), maxLength);
		return Prefixed(QStringLiteral("[引用]"), content.title, maxLength);
	case JMessageType::Transfer:
		return Prefixed(QStringLiteral("[转账]"), content.amount.isEmpty() ? content.title : content.amount, maxLength);
	case JMessageType::RedPacket:
		return Prefixed(QStringLiteral("[红包]"), content.title, maxLength);
	case JMessageType::Channel:
		return Prefixed(QStringLiteral("[视频号]"), content.title, maxLength);
	case JMessageType::GroupNotice:
		return Prefixed(QStringLiteral("[群公告]"), content.title, maxLength);
	default:
		return QStringLiteral("[类型 %1]").arg(message.rawType);
	}
}
