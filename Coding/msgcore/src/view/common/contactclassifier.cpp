#include "contactclassifier.h"

#include <QStringList>

namespace
{
const QStringList &systemUserNames()
{
	static const QStringList names = {
		QStringLiteral("weixin"),
		QStringLiteral("filehelper"),
		QStringLiteral("fmessage"),
		QStringLiteral("medianote"),
		QStringLiteral("floatbottle"),
		QStringLiteral("qqmail"),
		QStringLiteral("@publicUser")
	};
	return names;
}

bool hasUserNamePrefix(const QString &userName, const QString &prefix)
{
	return userName.startsWith(prefix, Qt::CaseSensitive);
}

bool isNumericUserName(const QString &userName)
{
	if (userName.isEmpty())
		return false;
	for (const QChar &character : userName)
	{
		if (!character.isDigit())
			return false;
	}
	return true;
}

constexpr std::int32_t officialVerifyFlag = 0x8;
constexpr std::int32_t contactTypeFriend = 0x1;
constexpr std::int32_t contactTypeChatroom = 0x2;
constexpr std::int32_t contactTypeNonFriend = 0x4;
}

bool JContactClassifier::isGroupUserName(const QString &userName)
{
	return userName.endsWith(QStringLiteral("@chatroom"), Qt::CaseSensitive);
}

bool JContactClassifier::isOfficialUserName(const QString &userName)
{
	return hasUserNamePrefix(userName, QStringLiteral("gh_"));
}

bool JContactClassifier::isEnterpriseUserName(const QString &userName)
{
	return userName.endsWith(QStringLiteral("@openim"), Qt::CaseSensitive);
}

bool JContactClassifier::isSystemUserName(const QString &userName)
{
	return systemUserNames().contains(userName, Qt::CaseSensitive);
}

JContactCategory JContactClassifier::classifyV4(const QString &userName, std::int32_t localType, std::int32_t flag,
	std::int32_t verifyFlag, bool hasRemark)
{
	if (isSystemUserName(userName))
		return JContactCategory::System;
	if (isGroupUserName(userName))
		return JContactCategory::Group;
	if (isOfficialUserName(userName) || (verifyFlag & officialVerifyFlag) != 0)
		return JContactCategory::OfficialAccount;
	if (isEnterpriseUserName(userName))
		return JContactCategory::Enterprise;
	switch (localType)
	{
	case 1:
		return JContactCategory::Friend;
	case 2:
		return JContactCategory::Group;
	case 3:
		return JContactCategory::Stranger;
	case 4:
		return JContactCategory::OfficialAccount;
	case 5:
	case 6:
		return JContactCategory::Enterprise;
	case 7:
		return JContactCategory::System;
	default:
		break;
	}
	if ((flag & 0x3) == 0x3 || hasRemark)
		return JContactCategory::Friend;
	if ((flag & contactTypeNonFriend) != 0)
		return JContactCategory::Stranger;
	if (isNumericUserName(userName))
		return JContactCategory::OfficialAccount;
	return JContactCategory::Stranger;
}

JContactCategory JContactClassifier::classifyV39(const QString &userName, std::int32_t type, std::int32_t verifyFlag,
	bool hasRemark)
{
	if (isSystemUserName(userName))
		return JContactCategory::System;
	if (isGroupUserName(userName) || (type & contactTypeChatroom) != 0)
		return JContactCategory::Group;
	if (isOfficialUserName(userName) || (verifyFlag & officialVerifyFlag) != 0)
		return JContactCategory::OfficialAccount;
	if (isEnterpriseUserName(userName))
		return JContactCategory::Enterprise;
	if ((type & contactTypeFriend) != 0)
		return JContactCategory::Friend;
	if (hasRemark)
		return JContactCategory::Friend;
	if (isNumericUserName(userName))
		return JContactCategory::OfficialAccount;
	return JContactCategory::Stranger;
}
