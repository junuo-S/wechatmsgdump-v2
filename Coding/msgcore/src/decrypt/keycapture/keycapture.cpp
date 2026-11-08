#include "decrypt/keycapture/keycapture.h"

#include <windows.h>

#include <cstdint>

#include <QDir>
#include <QFileInfo>
#include <QSet>

static constexpr wchar_t gs_pipeName[] = L"\\\\.\\pipe\\wechatmsgdump_hook";
static constexpr std::uint32_t gs_messageMagic = 0x574B4559;

struct KeyMessage
{
	std::uint32_t magic;
	std::uint32_t size;
	unsigned char key[32];
};

static bool InjectHook(quint32 processId, const QString &hookPath)
{
	const DWORD access = PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_QUERY_INFORMATION;
	HANDLE process = OpenProcess(access, FALSE, processId);
	if (!process)
		return false;
	const QString path = QDir::toNativeSeparators(hookPath);
	const SIZE_T size = (static_cast<SIZE_T>(path.size()) + 1) * sizeof(wchar_t);
	void *remotePath = VirtualAllocEx(process, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (!remotePath)
	{
		CloseHandle(process);
		return false;
	}
	bool injected = false;
	if (WriteProcessMemory(process, remotePath, reinterpret_cast<LPCVOID>(path.utf16()), size, nullptr))
	{
		const auto loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
		if (loadLibrary)
		{
			HANDLE thread = CreateRemoteThread(process, nullptr, 0, loadLibrary, remotePath, 0, nullptr);
			if (thread)
			{
				WaitForSingleObject(thread, 5000);
				DWORD exitCode = 0;
				GetExitCodeThread(thread, &exitCode);
				injected = exitCode != 0;
				CloseHandle(thread);
			}
		}
	}
	VirtualFreeEx(process, remotePath, 0, MEM_RELEASE);
	CloseHandle(process);
	return injected;
}

static HANDLE CreateCapturePipe()
{
	return CreateNamedPipeW(gs_pipeName, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 0, 65536, 0, nullptr);
}

static bool ConnectCapturePipe(HANDLE pipe, int timeoutMs)
{
	OVERLAPPED overlapped{};
	overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (!overlapped.hEvent)
		return false;
	bool connected = ConnectNamedPipe(pipe, &overlapped) != FALSE;
	if (!connected && GetLastError() == ERROR_IO_PENDING)
	{
		if (WaitForSingleObject(overlapped.hEvent, static_cast<DWORD>(timeoutMs)) == WAIT_OBJECT_0)
		{
			DWORD transferred = 0;
			connected = GetOverlappedResult(pipe, &overlapped, &transferred, FALSE) != FALSE;
		}
	}
	else if (!connected && GetLastError() == ERROR_PIPE_CONNECTED)
		connected = true;
	CloseHandle(overlapped.hEvent);
	return connected;
}

static void CollectKeys(HANDLE pipe, int timeoutMs, QList<QByteArray> &keys)
{
	QSet<QByteArray> seen;
	QByteArray buffer;
	const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(timeoutMs);
	while (GetTickCount64() < deadline)
	{
		KeyMessage message{};
		OVERLAPPED overlapped{};
		overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (!overlapped.hEvent)
			return;
		DWORD bytesRead = 0;
		const BOOL read = ReadFile(pipe, &message, sizeof(message), &bytesRead, &overlapped);
		if (!read && GetLastError() == ERROR_IO_PENDING)
		{
			const ULONGLONG remaining = deadline - GetTickCount64();
			if (WaitForSingleObject(overlapped.hEvent, static_cast<DWORD>(remaining)) != WAIT_OBJECT_0)
			{
				CancelIoEx(pipe, &overlapped);
				CloseHandle(overlapped.hEvent);
				break;
			}
			GetOverlappedResult(pipe, &overlapped, &bytesRead, FALSE);
		}
		CloseHandle(overlapped.hEvent);
		if (bytesRead == 0)
			continue;
		buffer.append(reinterpret_cast<const char *>(&message), static_cast<qsizetype>(bytesRead));
		while (buffer.size() >= static_cast<qsizetype>(sizeof(KeyMessage)))
		{
			KeyMessage current{};
			CopyMemory(&current, buffer.constData(), sizeof(current));
			buffer.remove(0, sizeof(current));
			if (current.magic != gs_messageMagic || current.size != 32)
				continue;
			const QByteArray key(reinterpret_cast<const char *>(current.key), 32);
			if (!seen.contains(key))
			{
				seen.insert(key);
				keys.append(key);
			}
		}
	}
}

QList<QByteArray> JWeChatKeyCapture::capture(quint32 processId, const QString &hookPath, int timeoutMs)
{
	QList<QByteArray> keys;
	if (!QFileInfo::exists(hookPath))
		return keys;
	HANDLE pipe = CreateCapturePipe();
	if (pipe == INVALID_HANDLE_VALUE)
		return keys;
	const bool injected = InjectHook(processId, hookPath);
	const bool connected = injected && ConnectCapturePipe(pipe, 5000);
	if (connected)
		CollectKeys(pipe, timeoutMs, keys);
	DisconnectNamedPipe(pipe);
	CloseHandle(pipe);
	return keys;
}
