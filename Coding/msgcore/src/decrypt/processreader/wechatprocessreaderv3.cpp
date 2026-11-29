#include "decrypt/processreader/wechatprocessreaderv3.h"

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <array>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include "decrypt/processreader/processreaderfactory.h"

static quintptr FindModuleBase(DWORD pid, const wchar_t *moduleName)
{
	HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
	if (!process)
		return 0;
	HMODULE modules[1024]{};
	DWORD needed = 0;
	quintptr baseAddress = 0;
	if (EnumProcessModules(process, modules, sizeof(modules), &needed))
	{
		for (DWORD index = 0; index < needed / sizeof(HMODULE); ++index)
		{
			wchar_t name[MAX_PATH]{};
			if (GetModuleBaseNameW(process, modules[index], name, MAX_PATH) && _wcsicmp(name, moduleName) == 0)
			{
				baseAddress = reinterpret_cast<quintptr>(modules[index]);
				break;
			}
		}
	}
	CloseHandle(process);
	return baseAddress;
}

static DWORD_PTR ByteArrayToAddress(const BYTE *byte, size_t pointerLength)
{
	DWORD_PTR address = 0;
	for (size_t index = 0; index < pointerLength; index++)
	{
		const long long temp = byte[pointerLength - 1 - index];
		address |= static_cast<DWORD_PTR>(temp) << (8 * (pointerLength - 1 - index));
	}
	return address;
}

static std::string DecToHex(size_t decimal)
{
	static const std::string hexBase = "0123456789ABCDEF";
	std::string result;
	while (decimal > 0)
	{
		result.insert(result.begin(), hexBase[decimal % 16]);
		decimal /= 16;
	}
	if (result.length() < 2)
		result.insert(result.begin(), '0');
	return result;
}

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
	const quintptr moduleBase = FindModuleBase(capture.pid, L"WeChatWin.dll");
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
	if (!ReadProcessMemory(process, reinterpret_cast<LPCVOID>(moduleBase + secretKeyOffset), keyPointerBuffer.data(), pointerLength, NULL))
	{
		CloseHandle(process);
		return std::nullopt;
	}
	const DWORD_PTR keyAddress = ByteArrayToAddress(keyPointerBuffer.data(), pointerLength);
	static constexpr int keyLength = 32;
	std::array<BYTE, keyLength> keyBuffer{};
	if (!ReadProcessMemory(process, reinterpret_cast<LPCVOID>(keyAddress), keyBuffer.data(), keyLength, NULL))
	{
		CloseHandle(process);
		return std::nullopt;
	}
	QByteArray key;
	key.reserve(keyLength * 2);
	for (const BYTE value : keyBuffer)
		key.append(DecToHex(value));
	CloseHandle(process);
	if (key.size() != keyLength * 2)
		return std::nullopt;
	return key;
}

DECLAREFACTORY_PROCESS_READER(WeChatVersion::V39Version, JWeChatProcessReaderV3, JWeChatProcessReaderV3);
