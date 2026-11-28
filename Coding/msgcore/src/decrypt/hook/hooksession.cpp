#include "decrypt/hook/hooksession.h"

#include <QDir>
#include <QFileInfo>

#include <cstdint>
#include <string>
#include <vector>

#include "hook_ipc.h"

static constexpr DWORD gs_startWriteTimeoutMs = 5000;
static constexpr DWORD gs_startReplyTimeoutMs = 20000;
static constexpr DWORD gs_injectionTimeoutMs = 20000;
static constexpr DWORD gs_stopTimeoutMs = 2000;
static constexpr DWORD gs_joinTimeoutMs = 5000;

JHookSession::JHookSession(std::uint32_t processId, QString modulePath)
    : m_processId(processId)
    , m_modulePath(std::move(modulePath))
{
}

JHookSession::~JHookSession()
{
	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		DisconnectNamedPipe(m_pipe);
		CloseHandle(m_pipe);
		m_pipe = INVALID_HANDLE_VALUE;
	}
	if (m_event != nullptr)
	{
		CloseHandle(m_event);
		m_event = nullptr;
	}
}

bool JHookSession::connect(SECURITY_ATTRIBUTES *attributes, DWORD timeoutMs, QString *errorMessage)
{
	if (!createChannel(attributes))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to create the hook channel (%1)").arg(GetLastError());
		return false;
	}
	if (!injectModule(errorMessage))
		return false;
	if (!acceptClient(timeoutMs))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module did not connect");
		return false;
	}
	return true;
}

bool JHookSession::start(std::uint64_t aesRva, const QByteArray &prologue, const std::string &journalName, const std::string &eventName, QString *errorMessage)
{
	const std::int32_t sequenceId = 1;
	hookipc::StartRequest request;
	request.aesRva = static_cast<std::int64_t>(aesRva);
	request.prologue.reserve(static_cast<std::size_t>(prologue.size()));
	for (const char value : prologue)
		request.prologue.push_back(static_cast<std::uint8_t>(value));
	request.journalName = journalName;
	request.eventName = eventName;
	if (!writeFrame(hookipc::EncodeStartCall(sequenceId, request), gs_startWriteTimeoutMs))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to send the start command to the hook module");
		return false;
	}
	std::vector<std::uint8_t> reply;
	if (!readFrame(reply, gs_startReplyTimeoutMs))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module did not answer the start command");
		return false;
	}
	hookipc::Reader reader(reply.data(), reply.size());
	std::string name;
	hookipc::MessageType type = hookipc::MessageType::Call;
	std::int32_t replySequenceId = 0;
	if (!reader.message(name, type, replySequenceId) || type != hookipc::MessageType::Reply || replySequenceId != sequenceId)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module answered with an invalid message");
		return false;
	}
	hookipc::StartReply parsed;
	if (!hookipc::DecodeStartReply(reader, parsed))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module answered with an invalid start reply");
		return false;
	}
	if (!parsed.ok)
	{
		if (errorMessage)
		{
			const QString detail = QString::fromStdString(parsed.error);
			*errorMessage = detail.isEmpty() ? QStringLiteral("The hook module failed to install the AES hook") : detail;
		}
		return false;
	}
	return true;
}

void JHookSession::stop()
{
	if (m_pipe == INVALID_HANDLE_VALUE)
		return;
	const std::int32_t sequenceId = 2;
	if (!writeFrame(hookipc::EncodeStopCall(sequenceId), gs_stopTimeoutMs))
		return;
	std::vector<std::uint8_t> reply;
	if (!readFrame(reply, gs_stopTimeoutMs))
		return;
	hookipc::Reader reader(reply.data(), reply.size());
	std::string name;
	hookipc::MessageType type = hookipc::MessageType::Call;
	std::int32_t replySequenceId = 0;
	if (!reader.message(name, type, replySequenceId) || type != hookipc::MessageType::Reply || replySequenceId != sequenceId)
		return;
	bool stopped = false;
	hookipc::DecodeStopReply(reader, stopped);
}

bool JHookSession::createChannel(SECURITY_ATTRIBUTES *attributes)
{
	m_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (m_event == nullptr)
		return false;
	const std::wstring name = hookipc::PipeName(m_processId);
	m_pipe = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
	                          PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 64 * 1024, 64 * 1024, 0, attributes);
	if (m_pipe == INVALID_HANDLE_VALUE)
	{
		CloseHandle(m_event);
		m_event = nullptr;
		return false;
	}
	return true;
}

bool JHookSession::injectModule(QString *errorMessage)
{
	const QFileInfo moduleInfo(m_modulePath);
	if (!moduleInfo.exists())
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Hook module not found: %1").arg(QDir::toNativeSeparators(m_modulePath));
		return false;
	}
	const DWORD access = PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE;
	HANDLE process = OpenProcess(access, FALSE, m_processId);
	if (process == nullptr)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to open WeChat (%1)").arg(GetLastError());
		return false;
	}
	const std::wstring path = QDir::toNativeSeparators(moduleInfo.absoluteFilePath()).toStdWString();
	const SIZE_T size = (path.size() + 1) * sizeof(wchar_t);
	void *remote = VirtualAllocEx(process, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (remote == nullptr)
	{
		const DWORD error = GetLastError();
		CloseHandle(process);
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to allocate memory in WeChat (%1)").arg(error);
		return false;
	}
	bool injected = false;
	bool finished = true;
	QString failure = QStringLiteral("WeChat rejected the hook module");
	if (!WriteProcessMemory(process, remote, path.c_str(), size, nullptr))
		failure = QStringLiteral("Failed to write the hook module path into WeChat (%1)").arg(GetLastError());
	else
	{
		const auto loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
		if (loadLibrary == nullptr)
			failure = QStringLiteral("LoadLibraryW is not available");
		else
		{
			HANDLE thread = CreateRemoteThread(process, nullptr, 0, loadLibrary, remote, 0, nullptr);
			if (thread == nullptr)
				failure = QStringLiteral("Failed to create the injection thread (%1)").arg(GetLastError());
			else
			{
				if (WaitForSingleObject(thread, gs_injectionTimeoutMs) != WAIT_OBJECT_0)
				{
					finished = false;
					failure = QStringLiteral("The injection thread timed out");
				}
				else
				{
					DWORD exitCode = 0;
					if (GetExitCodeThread(thread, &exitCode) == FALSE || exitCode == 0)
						failure = QStringLiteral("WeChat rejected the hook module");
					else
						injected = true;
				}
				CloseHandle(thread);
			}
		}
	}
	if (finished)
		VirtualFreeEx(process, remote, 0, MEM_RELEASE);
	CloseHandle(process);
	if (!injected && errorMessage)
		*errorMessage = failure;
	return injected;
}

bool JHookSession::acceptClient(DWORD timeoutMs)
{
	const ULONGLONG deadline = GetTickCount64() + timeoutMs;
	for (;;)
	{
		const ULONGLONG now = GetTickCount64();
		if (now >= deadline)
			return false;
		OVERLAPPED overlapped{};
		overlapped.hEvent = m_event;
		ResetEvent(m_event);
		const BOOL started = ConnectNamedPipe(m_pipe, &overlapped);
		bool connected = false;
		if (started)
			connected = true;
		else
		{
			const DWORD error = GetLastError();
			if (error == ERROR_PIPE_CONNECTED)
				connected = true;
			else if (error == ERROR_IO_PENDING)
			{
				if (WaitForSingleObject(m_event, static_cast<DWORD>(deadline - now)) != WAIT_OBJECT_0)
				{
					CancelIoEx(m_pipe, &overlapped);
					WaitForSingleObject(m_event, gs_joinTimeoutMs);
					return false;
				}
				DWORD transferred = 0;
				connected = GetOverlappedResult(m_pipe, &overlapped, &transferred, FALSE) != FALSE;
			}
		}
		if (!connected)
			return false;
		ULONG clientProcessId = 0;
		if (GetNamedPipeClientProcessId(m_pipe, &clientProcessId) && clientProcessId == m_processId)
			return true;
		DisconnectNamedPipe(m_pipe);
	}
}

bool JHookSession::readFrame(std::vector<std::uint8_t> &payload, DWORD timeoutMs)
{
	std::uint8_t header[4]{};
	if (!readExact(header, sizeof(header), timeoutMs))
		return false;
	std::uint32_t size = 0;
	if (!hookipc::ParseFrameSize(header, size))
		return false;
	payload.assign(size, 0);
	return readExact(payload.data(), static_cast<DWORD>(size), timeoutMs);
}

bool JHookSession::writeFrame(const std::vector<std::uint8_t> &payload, DWORD timeoutMs)
{
	const std::vector<std::uint8_t> frame = hookipc::Frame(payload);
	return writeExact(frame.data(), static_cast<DWORD>(frame.size()), timeoutMs);
}

bool JHookSession::readExact(void *buffer, DWORD size, DWORD timeoutMs)
{
	if (m_pipe == INVALID_HANDLE_VALUE || m_event == nullptr)
		return false;
	auto *bytes = static_cast<std::uint8_t *>(buffer);
	DWORD offset = 0;
	while (offset < size)
	{
		OVERLAPPED overlapped{};
		overlapped.hEvent = m_event;
		ResetEvent(m_event);
		DWORD read = 0;
		const DWORD chunk = size - offset;
		if (!ReadFile(m_pipe, bytes + offset, chunk, &read, &overlapped))
		{
			const DWORD error = GetLastError();
			if (error != ERROR_IO_PENDING)
				return false;
			if (WaitForSingleObject(m_event, timeoutMs) != WAIT_OBJECT_0)
			{
				CancelIoEx(m_pipe, &overlapped);
				WaitForSingleObject(m_event, gs_joinTimeoutMs);
				return false;
			}
			if (!GetOverlappedResult(m_pipe, &overlapped, &read, FALSE))
				return false;
		}
		if (read == 0)
			return false;
		offset += read;
	}
	return true;
}

bool JHookSession::writeExact(const void *buffer, DWORD size, DWORD timeoutMs)
{
	if (m_pipe == INVALID_HANDLE_VALUE || m_event == nullptr)
		return false;
	const auto *bytes = static_cast<const std::uint8_t *>(buffer);
	DWORD offset = 0;
	while (offset < size)
	{
		OVERLAPPED overlapped{};
		overlapped.hEvent = m_event;
		ResetEvent(m_event);
		DWORD written = 0;
		const DWORD chunk = size - offset;
		if (!WriteFile(m_pipe, bytes + offset, chunk, &written, &overlapped))
		{
			const DWORD error = GetLastError();
			if (error != ERROR_IO_PENDING)
				return false;
			if (WaitForSingleObject(m_event, timeoutMs) != WAIT_OBJECT_0)
			{
				CancelIoEx(m_pipe, &overlapped);
				WaitForSingleObject(m_event, gs_joinTimeoutMs);
				return false;
			}
			if (!GetOverlappedResult(m_pipe, &overlapped, &written, FALSE))
				return false;
		}
		if (written == 0)
			return false;
		offset += written;
	}
	return true;
}
