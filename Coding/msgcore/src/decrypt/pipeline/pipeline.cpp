#include "decrypt/pipeline/pipeline.h"

#include <QList>
#include <QPair>

#include <memory>

#include "decrypt/processreader/processreaderfactory.h"
#include <windows.h>
#include <tlhelp32.h>

static std::uint32_t FindProcessIdByName(const QString &processFileName)
{
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return 0;
	PROCESSENTRY32W entry{};
	entry.dwSize = sizeof(entry);
	std::uint32_t result = 0;
	if (Process32FirstW(snapshot, &entry))
	{
		do
		{
			if (_wcsicmp(entry.szExeFile, reinterpret_cast<const wchar_t *>(processFileName.utf16())) == 0)
			{
				result = entry.th32ProcessID;
				break;
			}
		} while (Process32NextW(snapshot, &entry));
	}
	CloseHandle(snapshot);
	return result;
}

static const QList<QPair<WeChatVersion, QString>> &VersionProcessNames()
{
	static const QList<QPair<WeChatVersion, QString>> s_versionProcessNames = {{WeChatVersion::V39Version, QStringLiteral("WeChat.exe")},
	                                                                           {WeChatVersion::V42Version, QStringLiteral("Weixin.exe")}};
	return s_versionProcessNames;
}

std::optional<WeChatProcessInfo> JPipeline::read() const
{
	for (const QPair<WeChatVersion, QString> &versionProcess : VersionProcessNames())
	{
		if (FindProcessIdByName(versionProcess.second) == 0)
			continue;
		const std::unique_ptr<IWeChatProcessReader> processReader = JWeChatProcessReaderFactory::createInstance(versionProcess.first);
		if (!processReader)
			return std::nullopt;
		return processReader->read();
	}
	return std::nullopt;
}
