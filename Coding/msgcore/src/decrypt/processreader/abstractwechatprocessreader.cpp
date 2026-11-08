#include "decrypt/processreader/abstractwechatprocessreader.h"

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <winver.h>

#include <cstddef>
#include <cstdint>
#include <utility>

struct SystemHandleEntry
{
	void *object;
	std::uintptr_t processId;
	void *handle;
	std::uint32_t grantedAccess;
	std::uint16_t creatorBackTraceIndex;
	std::uint16_t objectTypeIndex;
	std::uint32_t handleAttributes;
	std::uint32_t reserved;
};

struct SystemHandleTable
{
	std::uintptr_t handleCount;
	std::uintptr_t reserved;
	SystemHandleEntry entries[1];
};

using NtQuerySystemInformationFunction = LONG(WINAPI *)(ULONG, void *, ULONG, ULONG *);

static QString QueryExecutablePath(DWORD pid)
{
	HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
	if (!process)
		return QString();
	HMODULE module = nullptr;
	DWORD needed = 0;
	QString executable;
	if (EnumProcessModules(process, &module, sizeof(module), &needed))
	{
		wchar_t buffer[MAX_PATH]{};
		if (GetModuleFileNameExW(process, module, buffer, MAX_PATH))
			executable = QString::fromWCharArray(buffer);
	}
	CloseHandle(process);
	return executable;
}

static QString QueryFileVersion(const QString &path)
{
	DWORD ignored = 0;
	const auto *filePath = reinterpret_cast<const wchar_t *>(path.utf16());
	const DWORD size = GetFileVersionInfoSizeW(filePath, &ignored);
	if (size == 0)
		return QString();
	std::vector<std::byte> buffer(size);
	if (!GetFileVersionInfoW(filePath, 0, size, buffer.data()))
		return QString();
	VS_FIXEDFILEINFO *info = nullptr;
	UINT length = 0;
	if (!VerQueryValueW(buffer.data(), L"\\", reinterpret_cast<void **>(&info), &length) || !info)
		return QString();
	wchar_t text[64];
	const unsigned major = HIWORD(info->dwFileVersionMS);
	const unsigned minor = LOWORD(info->dwFileVersionMS);
	const unsigned build = HIWORD(info->dwFileVersionLS);
	const unsigned revision = LOWORD(info->dwFileVersionLS);
	swprintf_s(text, L"%u.%u.%u.%u", major, minor, build, revision);
	return QString::fromWCharArray(text);
}

static NtQuerySystemInformationFunction ResolveNtQuerySystemInformation()
{
	const HMODULE module = GetModuleHandleW(L"ntdll.dll");
	if (!module)
		return nullptr;
	return reinterpret_cast<NtQuerySystemInformationFunction>(GetProcAddress(module, "NtQuerySystemInformation"));
}

static std::vector<std::byte> QuerySystemHandles()
{
	const NtQuerySystemInformationFunction query = ResolveNtQuerySystemInformation();
	if (!query)
	{
		return {};
	}
	constexpr ULONG SystemExtendedHandleInformation = 64;
	constexpr LONG StatusInfoLengthMismatch = static_cast<LONG>(0xC0000004u);
	std::size_t size = 1 << 20;
	for (int attempt = 0; attempt < 16; ++attempt)
	{
		std::vector<std::byte> buffer(size);
		ULONG returned = 0;
		const LONG status = query(SystemExtendedHandleInformation, buffer.data(), static_cast<ULONG>(size), &returned);
		if (status == 0)
		{
			buffer.resize(returned);
			return buffer;
		}
		if (status != StatusInfoLengthMismatch)
		{
			return {};
		}
		size *= 2;
	}
	return {};
}

static QStringList QueryOpenFiles(DWORD pid)
{
	QStringList paths;
	HANDLE process = OpenProcess(PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION, FALSE, pid);
	if (!process)
		return paths;
	const std::vector<std::byte> buffer = QuerySystemHandles();
	if (!buffer.empty())
	{
		const auto *table = reinterpret_cast<const SystemHandleTable *>(buffer.data());
		for (std::uintptr_t i = 0; i < table->handleCount; ++i)
		{
			const SystemHandleEntry &entry = table->entries[i];
			if (entry.processId != pid)
				continue;
			HANDLE duplicated = nullptr;
			if (!DuplicateHandle(process, entry.handle, GetCurrentProcess(), &duplicated, 0, FALSE, DUPLICATE_SAME_ACCESS))
				continue;
			if (GetFileType(duplicated) == FILE_TYPE_DISK)
			{
				wchar_t path[32768];
				const DWORD length = GetFinalPathNameByHandleW(duplicated, path, static_cast<DWORD>(_countof(path)), FILE_NAME_NORMALIZED);
				if (length > 0 && static_cast<std::size_t>(length) < _countof(path))
				{
					QString full = QString::fromWCharArray(path, static_cast<int>(length));
					if (full.startsWith(QStringLiteral("\\\\?\\")))
						full.remove(0, 4);
					paths.append(std::move(full));
				}
			}
			CloseHandle(duplicated);
		}
	}
	CloseHandle(process);
	return paths;
}

static DWORD GetProcessIdByName(const wchar_t *processName)
{
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return 0;
	PROCESSENTRY32W entry{};
	entry.dwSize = sizeof(entry);
	DWORD processId = 0;
	for (BOOL result = Process32FirstW(snapshot, &entry); result; result = Process32NextW(snapshot, &entry))
	{
		if (_wcsicmp(entry.szExeFile, processName) == 0)
		{
			processId = entry.th32ProcessID;
			break;
		}
	}
	CloseHandle(snapshot);
	return processId;
}

std::optional<AbstractWeChatProcessReader::ProcessCapture> AbstractWeChatProcessReader::capture() const
{
	DWORD processId = GetProcessIdByName(processFileName());
	if (processId == 0)
		return std::nullopt;
	QString executable = QueryExecutablePath(processId);
	if (executable.isEmpty())
		return std::nullopt;
	ProcessCapture capture;
	capture.pid = processId;
	capture.executable = std::move(executable);
	capture.fileVersion = QueryFileVersion(capture.executable);
	capture.openFiles = QueryOpenFiles(processId);
	return capture;
}

std::optional<WeChatProcessInfo> AbstractWeChatProcessReader::read() const
{
	const std::optional<ProcessCapture> processCapture = capture();
	if (!processCapture)
		return std::nullopt;
	const QString versionText = resolveVersionText(*processCapture);
	WeChatProcessInfo info;
	info.pid = processCapture->pid;
	info.executable = processCapture->executable;
	info.versionText = versionText;
	info.version = parseVersion(versionText);
	info.installPath = resolveInstallPath(*processCapture, versionText);
	const QString dataRoot = resolveDataRoot(*processCapture);
	if (!dataRoot.isEmpty())
	{
		info.dataPath = dataRoot;
		info.wxid = resolveAccountId(dataRoot);
	}
	return info;
}

std::optional<QByteArray> AbstractWeChatProcessReader::readKey() const
{
	const std::optional<ProcessCapture> processCapture = capture();
	if (!processCapture)
		return std::nullopt;
	return readKey(*processCapture);
}

WeChatVersion AbstractWeChatProcessReader::parseVersion(const QString &text)
{
	int parts[4]{0, 0, 0, 0};
	int index = 0;
	int value = 0;
	bool digital = false;
	for (const QChar ch : text)
	{
		if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))
		{
			value = value * 10 + (ch.unicode() - '0');
			digital = true;
			continue;
		}
		if (ch == QLatin1Char('.'))
		{
			if (!digital || index >= 3)
				return WeChatVersion::UnknownVersion;
			parts[index++] = value;
			value = 0;
			digital = false;
			continue;
		}
		return WeChatVersion::UnknownVersion;
	}
	if (!digital || index != 3)
		return WeChatVersion::UnknownVersion;
	parts[3] = value;
	if (parts[0] == 3 && parts[1] == 9)
		return WeChatVersion::V39Version;
	if (parts[0] == 4 && parts[1] == 1)
		return WeChatVersion::V41Version;
	if (parts[0] == 4 && parts[1] == 2)
		return WeChatVersion::V42Version;
	return WeChatVersion::UnknownVersion;
}

QString AbstractWeChatProcessReader::firstDatabaseRoot(const QStringList &openFiles, const QString &segment)
{
	for (const QString &openFile : openFiles)
	{
		if (!openFile.endsWith(QStringLiteral(".db")))
			continue;
		const qsizetype position = openFile.indexOf(segment);
		if (position <= 0)
			continue;
		return openFile.left(position);
	}
	return QString();
}
