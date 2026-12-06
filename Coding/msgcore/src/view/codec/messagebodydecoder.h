#pragma once

#include <QString>

#include "view_types.h"

struct JMessageBodyInput
{
	std::uint32_t rawType = 0;
	std::uint32_t rawSubType = 0;
	QString payload;
	bool isGroup = false;
	QString senderUserName;
};

class JMessageBodyDecoder
{
public:
	static JMessageType decode(const JMessageBodyInput &input, JViewContent *content);
	static std::uint32_t mapPackedSubType(std::uint32_t subType);
};
