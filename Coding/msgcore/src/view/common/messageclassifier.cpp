#include "view/common/messageclassifier.h"

#include <QStringList>

static const QStringList &SystemTalkers()
{
	static const QStringList talkers = {
		QStringLiteral("weixin"),
		QStringLiteral("filehelper"),
		QStringLiteral("fmessage"),
		QStringLiteral("medianote"),
		QStringLiteral("floatbottle"),
		QStringLiteral("qqmail"),
		QStringLiteral("@publicUser")};
	return talkers;
}

JMessageType JMessageClassifier::classify(std::uint32_t rawType, std::uint32_t subType)
{
	switch (rawType)
	{
	case 1:
		return JMessageType::Text;
	case 3:
		return JMessageType::Image;
	case 34:
		return JMessageType::Voice;
	case 42:
		return JMessageType::ContactCard;
	case 43:
		return JMessageType::Video;
	case 47:
		return JMessageType::Sticker;
	case 48:
		return JMessageType::Location;
	case 49:
		break;
	case 50:
		return JMessageType::Call;
	case 10000:
		return subType == 4 ? JMessageType::Pat : JMessageType::SystemNotice;
	case 10002:
	case 11000:
		return JMessageType::SystemNotice;
	default:
		return JMessageType::Unknown;
	}
	switch (subType)
	{
	case 4:
	case 5:
		return JMessageType::Link;
	case 6:
		return JMessageType::File;
	case 8:
		return JMessageType::Sticker;
	case 19:
		return JMessageType::MergedForward;
	case 33:
	case 36:
		return JMessageType::MiniProgram;
	case 57:
		return JMessageType::Quote;
	case 63:
	case 76:
		return JMessageType::Channel;
	case 87:
		return JMessageType::GroupNotice;
	case 2000:
		return JMessageType::Transfer;
	case 2002:
		return JMessageType::RedPacket;
	default:
		return JMessageType::Unknown;
	}
}

bool JMessageClassifier::isGroupTalker(const QString &userName)
{
	return userName.endsWith(QStringLiteral("@chatroom"));
}

bool JMessageClassifier::isSystemTalker(const QString &userName)
{
	return SystemTalkers().contains(userName);
}

JConversationType JMessageClassifier::conversationType(const QString &userName)
{
	if (userName.endsWith(QStringLiteral("@chatroom")))
		return JConversationType::Group;
	if (userName.endsWith(QStringLiteral("@openim")))
		return JConversationType::Enterprise;
	if (userName.startsWith(QStringLiteral("gh_")))
		return JConversationType::Official;
	if (isSystemTalker(userName))
		return JConversationType::System;
	return JConversationType::Friend;
}

QString JMessageClassifier::typeLabel(JMessageType type)
{
	switch (type)
	{
	case JMessageType::Text:
		return QStringLiteral("文本");
	case JMessageType::Image:
		return QStringLiteral("图片");
	case JMessageType::Voice:
		return QStringLiteral("语音");
	case JMessageType::Video:
		return QStringLiteral("视频");
	case JMessageType::Sticker:
		return QStringLiteral("表情");
	case JMessageType::File:
		return QStringLiteral("文件");
	case JMessageType::Link:
		return QStringLiteral("链接");
	case JMessageType::MiniProgram:
		return QStringLiteral("小程序");
	case JMessageType::MergedForward:
		return QStringLiteral("聊天记录");
	case JMessageType::Quote:
		return QStringLiteral("引用");
	case JMessageType::Transfer:
		return QStringLiteral("转账");
	case JMessageType::RedPacket:
		return QStringLiteral("红包");
	case JMessageType::Location:
		return QStringLiteral("位置");
	case JMessageType::ContactCard:
		return QStringLiteral("名片");
	case JMessageType::GroupNotice:
		return QStringLiteral("群公告");
	case JMessageType::Channel:
		return QStringLiteral("视频号");
	case JMessageType::Call:
		return QStringLiteral("通话");
	case JMessageType::SystemNotice:
		return QStringLiteral("系统消息");
	case JMessageType::Pat:
		return QStringLiteral("拍一拍");
	default:
		return QStringLiteral("未知");
	}
}
