#include "view/service/namedirectory.h"

void JNameDirectory::setContacts(const QHash<QString, JViewContact> &contacts)
{
	m_contacts = contacts;
}

QString JNameDirectory::displayName(const QString &userName, const QString &fallback) const
{
	const auto it = m_contacts.constFind(userName);
	if (it != m_contacts.cend())
	{
		if (!it->remark.isEmpty())
			return it->remark;
		if (!it->name.isEmpty())
			return it->name;
	}
	if (!fallback.isEmpty())
		return fallback;
	const QString builtin = builtinName(userName);
	if (!builtin.isEmpty())
		return builtin;
	return userName;
}

const QHash<QString, JViewContact> &JNameDirectory::contacts() const
{
	return m_contacts;
}

QString JNameDirectory::builtinName(const QString &userName)
{
	if (userName == QStringLiteral("filehelper"))
		return QStringLiteral("文件传输助手");
	if (userName == QStringLiteral("weixin"))
		return QStringLiteral("微信团队");
	if (userName == QStringLiteral("fmessage"))
		return QStringLiteral("朋友推荐消息");
	if (userName == QStringLiteral("medianote"))
		return QStringLiteral("语音记事本");
	if (userName == QStringLiteral("floatbottle"))
		return QStringLiteral("漂流瓶");
	if (userName == QStringLiteral("@publicUser"))
		return QStringLiteral("订阅号");
	if (userName == QStringLiteral("qqmail"))
		return QStringLiteral("QQ邮箱提醒");
	return QString();
}
