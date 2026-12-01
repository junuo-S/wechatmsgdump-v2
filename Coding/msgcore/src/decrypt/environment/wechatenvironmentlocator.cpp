#include "decrypt/environment/wechatenvironmentlocator.h"

#include <QList>

#include <memory>

#include "decrypt/processreader/processreaderfactory.h"
#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.environment");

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
		{
			JUNUOLOG_DEBUG("no process reader is available for WeChat version 0x{:04x}", static_cast<unsigned>(version));
			continue;
		}
		std::optional<WeChatProcessInfo> info = reader->read();
		if (info)
		{
			JUNUOLOG_DEBUG("located WeChat version 0x{:04x} at pid {}", static_cast<unsigned>(info->version), info->pid);
			return info;
		}
		JUNUOLOG_DEBUG("no running WeChat version 0x{:04x} process was found", static_cast<unsigned>(version));
	}
	return std::nullopt;
}
