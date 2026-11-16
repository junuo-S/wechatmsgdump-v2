#include "decrypt/environment/wechatenvironmentlocator.h"

#include <QList>

#include <memory>

#include "decrypt/processreader/processreaderfactory.h"

static const QList<WeChatVersion> &CandidateVersions()
{
	static const QList<WeChatVersion> s_versions = {WeChatVersion::V4Version, WeChatVersion::V39Version};
	return s_versions;
}

std::optional<WeChatProcessInfo> JWeChatEnvironmentLocator::locate()
{
	for (const WeChatVersion version : CandidateVersions())
	{
		const std::unique_ptr<IWeChatProcessReader> reader = JWeChatProcessReaderFactory::createInstance(version);
		if (!reader)
			continue;
		std::optional<WeChatProcessInfo> info = reader->read();
		if (info)
			return info;
	}
	return std::nullopt;
}
