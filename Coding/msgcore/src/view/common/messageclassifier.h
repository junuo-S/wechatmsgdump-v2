#pragma once

#include <QString>

#include "view_types.h"

class JMessageClassifier
{
public:
	static JMessageType classify(std::uint32_t rawType, std::uint32_t subType);
	static JConversationType conversationType(const QString &userName);
	static bool isGroupTalker(const QString &userName);
	static bool isSystemTalker(const QString &userName);
	static QString typeLabel(JMessageType type);
};
