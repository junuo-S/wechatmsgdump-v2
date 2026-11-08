#pragma once

#include <QString>

#include <cstdint>
#include <optional>

#include "core_types.h"

struct WeChatProcessInfo
{
	std::uint32_t pid = 0;
	QString executable;
	QString installPath;
	QString dataPath;
	QString versionText;
	QString wxid;
	WeChatVersion version = WeChatVersion::UnknownVersion;
};

class IWeChatProcessReader
{
public:
	virtual ~IWeChatProcessReader() = default;

	virtual std::optional<WeChatProcessInfo> read() const = 0;
};
