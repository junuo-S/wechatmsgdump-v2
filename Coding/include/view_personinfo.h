#pragma once

#include <QString>

#include "view_types.h"

class JPersonInfoBuilder
{
public:
	static JViewPersonInfo build(const QString &userName, const JViewContact &contact, const QString &fallbackName, bool isSelf, bool hasChatHistory)
	{
		JViewPersonInfo info;
		info.userName = !contact.userName.isEmpty() ? contact.userName : userName;
		info.nickName = contact.name;
		info.remark = contact.remark;
		info.alias = contact.alias;
		info.category = contact.category;
		info.known = !contact.userName.isEmpty();
		info.isSelf = isSelf;
		info.hasChatHistory = hasChatHistory || contact.hasChatHistory;
		info.displayName = resolveName(info, fallbackName);
		return info;
	}

private:
	static QString resolveName(const JViewPersonInfo &info, const QString &fallbackName)
	{
		if (!info.remark.isEmpty())
			return info.remark;
		if (!info.nickName.isEmpty())
			return info.nickName;
		if (!fallbackName.isEmpty())
			return fallbackName;
		if (!info.alias.isEmpty())
			return info.alias;
		return info.userName;
	}
};
