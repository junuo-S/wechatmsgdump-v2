#include "decrypt/processreader/abstractwechatprocessreader.h"

#include <QDir>
#include <QSettings>

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <winver.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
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

static DWORD FindWindowProcessId(const std::vector<DWORD> &processIds)
{
	struct SearchState
	{
		const std::vector<DWORD> *processIds;
		DWORD result;
	};
	SearchState state{&processIds, 0};
	EnumWindows(
	    [](HWND window, LPARAM parameter) -> BOOL
	    {
		    SearchState *state = reinterpret_cast<SearchState *>(parameter);
		    if (!IsWindowVisible(window))
			    return TRUE;
		    DWORD processId = 0;
		    GetWindowThreadProcessId(window, &processId);
		    for (const DWORD candidate : *state->processIds)
		    {
			    if (candidate == processId)
			    {
				    state->result = processId;
				    return FALSE;
			    }
		    }
		    return TRUE;
	    },
	    reinterpret_cast<LPARAM>(&state));
	return state.result;
}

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

static QStringList QueryOpenFiles(DWORD pid, const std::vector<std::byte> &buffer)
{
	QStringList paths;
	HANDLE process = OpenProcess(PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION, FALSE, pid);
	if (!process)
		return paths;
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

static std::vector<DWORD> GetProcessIdsByName(const wchar_t *processName)
{
	std::vector<DWORD> processIds;
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return processIds;
	PROCESSENTRY32W entry{};
	entry.dwSize = sizeof(entry);
	for (BOOL result = Process32FirstW(snapshot, &entry); result; result = Process32NextW(snapshot, &entry))
	{
		if (_wcsicmp(entry.szExeFile, processName) == 0)
			processIds.push_back(entry.th32ProcessID);
	}
	CloseHandle(snapshot);
	return processIds;
}

static std::unordered_map<DWORD, DWORD> GetProcessParents(const wchar_t *processName)
{
	std::unordered_map<DWORD, DWORD> parents;
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return parents;
	PROCESSENTRY32W entry{};
	entry.dwSize = sizeof(entry);
	for (BOOL result = Process32FirstW(snapshot, &entry); result; result = Process32NextW(snapshot, &entry))
	{
		if (_wcsicmp(entry.szExeFile, processName) == 0)
			parents[entry.th32ProcessID] = entry.th32ParentProcessID;
	}
	CloseHandle(snapshot);
	return parents;
}

std::optional<AbstractWeChatProcessReader::ProcessCapture> AbstractWeChatProcessReader::capture() const
{
	const std::vector<DWORD> processIds = GetProcessIdsByName(processFileName());
	if (processIds.empty())
		return std::nullopt;
	const DWORD windowProcessId = FindWindowProcessId(processIds);
	const std::unordered_map<DWORD, DWORD> parents = GetProcessParents(processFileName());
	const std::vector<std::byte> handleTable = QuerySystemHandles();
	ProcessCapture bestCapture;
	qsizetype bestScore = -1;
	for (const DWORD processId : processIds)
	{
		QString executable = QueryExecutablePath(processId);
		if (executable.isEmpty())
			continue;
		ProcessCapture candidate;
		candidate.pid = processId;
		candidate.executable = std::move(executable);
		candidate.fileVersion = QueryFileVersion(candidate.executable);
		candidate.openFiles = QueryOpenFiles(processId, handleTable);
		qsizetype score = 0;
		for (const QString &openFile : candidate.openFiles)
		{
			if (openFile.contains(QStringLiteral("db_storage"), Qt::CaseInsensitive))
				++score;
		}
		qsizetype childCount = 0;
		for (const auto &entry : parents)
		{
			if (entry.second == processId)
				++childCount;
		}
		score += childCount * 100;
		if (processId == windowProcessId)
			score += 1000;
		if (score > bestScore)
		{
			bestScore = score;
			bestCapture = std::move(candidate);
		}
	}
	if (bestCapture.executable.isEmpty())
		return std::nullopt;
	return bestCapture;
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
	QString dataRoot = resolveDataRoot(*processCapture);
	if (dataRoot.isEmpty())
	{
		QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("wechatmsgdump"), QStringLiteral("wechatmsgdump"));
		const QString cached = settings.value(QStringLiteral("wechat/dataRoot")).toString();
		if (!cached.isEmpty() && QDir(cached).exists(QStringLiteral("db_storage")))
			dataRoot = cached;
	}
	else
	{
		QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("wechatmsgdump"), QStringLiteral("wechatmsgdump"));
		settings.setValue(QStringLiteral("wechat/dataRoot"), dataRoot);
	}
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
	const QStringList parts = text.split(QLatin1Char('.'));
	if (parts.size() < 3 || parts.size() > 4)
		return WeChatVersion::UnknownVersion;
	int values[4]{0, 0, 0, 0};
	for (qsizetype index = 0; index < parts.size(); ++index)
	{
		bool ok = false;
		values[index] = parts.at(index).toInt(&ok);
		if (!ok || values[index] < 0)
			return WeChatVersion::UnknownVersion;
	}
	if (values[0] == 3 && values[1] == 9)
		return WeChatVersion::V39Version;
	if (values[0] == 4)
		return WeChatVersion::V4Version;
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
