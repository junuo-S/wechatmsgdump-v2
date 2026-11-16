#pragma once

#include <optional>

#include "decrypt/processreader/iwechatprocessreader.h"

class JWeChatEnvironmentLocator
{
public:
	static std::optional<WeChatProcessInfo> locate();
};
