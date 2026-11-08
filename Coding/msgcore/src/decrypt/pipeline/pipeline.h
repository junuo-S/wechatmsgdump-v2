#pragma once

#include <optional>

#include "decrypt/processreader/iwechatprocessreader.h"

class JPipeline
{
public:
	std::optional<WeChatProcessInfo> read() const;
};
