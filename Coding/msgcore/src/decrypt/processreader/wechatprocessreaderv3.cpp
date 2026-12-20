#include "decrypt/processreader/wechatprocessreaderv3.h"

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <array>
#include <cstdint>
#include <span>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include "decrypt/processreader/processreaderfactory.h"
#include "junuobase/core.h"

const wchar_t *JWeChatProcessReaderV3::processFileName() const
{
	return L"WeChat.exe";
}

QString JWeChatProcessReaderV3::resolveVersionText(const ProcessCapture &capture) const
{
	return capture.fileVersion;
}

QString JWeChatProcessReaderV3::resolveInstallPath(const ProcessCapture &capture, const QString &) const
{
	return QDir::toNativeSeparators(QFileInfo(capture.executable).absolutePath());
}

QString JWeChatProcessReaderV3::resolveDataRoot(const ProcessCapture &capture) const
{
	return firstDatabaseRoot(capture.openFiles, QStringLiteral("\\Msg\\"));
}

QString JWeChatProcessReaderV3::resolveAccountId(const QString &dataRoot) const
{
	return QFileInfo(dataRoot).fileName();
}

std::optional<QByteArray> JWeChatProcessReaderV3::readKey(const ProcessCapture &capture) const
{
	const quintptr moduleBase = junuo::base::process::ModuleBase(capture.pid, L"WeChatWin.dll");
	if (moduleBase == 0)
		return std::nullopt;
	QFile configFile(QStringLiteral(":/configs/offsetv3.json"));
	if (!configFile.open(QIODevice::ReadOnly))
		return std::nullopt;
	const QJsonObject versionInfo = QJsonDocument::fromJson(configFile.readAll()).object().value(capture.fileVersion).toObject();
	if (versionInfo.isEmpty())
		return std::nullopt;
	const quintptr secretKeyOffset = static_cast<quintptr>(versionInfo.value(QStringLiteral("secretkey")).toInteger());
	if (secretKeyOffset == 0)
		return std::nullopt;
	HANDLE process = OpenProcess(PROCESS_VM_READ, FALSE, capture.pid);
	if (!process)
		return std::nullopt;
	static const size_t pointerLength = sizeof(void *);
	std::array<BYTE, pointerLength> keyPointerBuffer{};
	if (!junuo::base::memory::Read(process, moduleBase + secretKeyOffset, keyPointerBuffer.data(), pointerLength))
	{
		CloseHandle(process);
		return std::nullopt;
	}
	const DWORD_PTR keyAddress = junuo::base::memory::FromBytes(keyPointerBuffer);
	static constexpr int keyLength = 32;
	std::array<BYTE, keyLength> keyBuffer{};
	if (!junuo::base::memory::Read(process, keyAddress, keyBuffer.data(), keyLength))
	{
		SecureZeroMemory(keyBuffer.data(), keyBuffer.size());
		SecureZeroMemory(keyPointerBuffer.data(), keyPointerBuffer.size());
		CloseHandle(process);
		return std::nullopt;
	}
	CloseHandle(process);
	const QByteArray key = QByteArray::fromStdString(junuo::base::text::ToHex(std::span<const std::uint8_t>(keyBuffer.data(), keyLength)));
	SecureZeroMemory(keyBuffer.data(), keyBuffer.size());
	SecureZeroMemory(keyPointerBuffer.data(), keyPointerBuffer.size());
	if (key.size() != keyLength * 2)
		return std::nullopt;
	return key;
}

DECLAREFACTORY_PROCESS_READER(WeChatVersion::V39Version, JWeChatProcessReaderV3, JWeChatProcessReaderV3);
