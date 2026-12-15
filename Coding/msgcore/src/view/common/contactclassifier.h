#pragma once

#include <QString>

#include <cstdint>

#include "view_types.h"

class JContactClassifier
{
public:
	static JContactCategory classifyV4(const QString &userName, std::int32_t localType, std::int32_t flag,
		std::int32_t verifyFlag, bool hasRemark);
	static JContactCategory classifyV39(const QString &userName, std::int32_t type, std::int32_t verifyFlag,
		bool hasRemark);

	static bool isGroupUserName(const QString &userName);
	static bool isOfficialUserName(const QString &userName);
	static bool isEnterpriseUserName(const QString &userName);
	static bool isSystemUserName(const QString &userName);
};
