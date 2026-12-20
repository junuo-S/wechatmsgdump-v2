#include "decrypt/hook/hooksession.h"

#include <QDir>
#include <QFileInfo>

#include <cstdint>
#include <string>
#include <vector>

#include "hook_protocol.h"
#include "junuobase/core.h"
#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.hook.session");

static constexpr DWORD gs_startWriteTimeoutMs = 5000;
static constexpr DWORD gs_startReplyTimeoutMs = 20000;
static constexpr DWORD gs_stopTimeoutMs = 5000;
static constexpr DWORD gs_joinTimeoutMs = 5000;

static bool IsWeChatProcess(HANDLE process, QString *imageName)
{
	wchar_t buffer[MAX_PATH * 4]{};
	DWORD size = static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0]));
	if (QueryFullProcessImageNameW(process, 0, buffer, &size) == FALSE)
		return false;
	const QString path = QString::fromWCharArray(buffer, static_cast<int>(size));
	const QString name = QFileInfo(path).fileName();
	if (imageName != nullptr)
		*imageName = name;
	return name.compare(QStringLiteral("Weixin.exe"), Qt::CaseInsensitive) == 0;
}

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

bool JHookSession::stop(QString *errorMessage)
{
	if (m_pipe == INVALID_HANDLE_VALUE || m_stopped)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook channel is not available");
		return false;
	}
	m_stopped = true;
	const std::int32_t sequenceId = 2;
	if (!writeFrame(hookipc::EncodeStopCall(sequenceId), gs_stopTimeoutMs))
	{
		JUNUOLOG_ERROR("failed to send the stop command to the hook module");
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to send the stop command to the hook module");
		return false;
	}
	std::vector<std::uint8_t> reply;
	if (!readFrame(reply, gs_stopTimeoutMs))
	{
		JUNUOLOG_ERROR("the hook module did not answer the stop command");
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module did not answer the stop command");
		return false;
	}
	hookipc::Reader reader(reply.data(), reply.size());
	std::string name;
	hookipc::MessageType type = hookipc::MessageType::Call;
	std::int32_t replySequenceId = 0;
	if (!reader.message(name, type, replySequenceId) || type != hookipc::MessageType::Reply || replySequenceId != sequenceId)
	{
		JUNUOLOG_ERROR("the hook module answered the stop command with an invalid message");
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module answered the stop command with an invalid message");
		return false;
	}
	bool stopped = false;
	if (!hookipc::DecodeStopReply(reader, stopped))
	{
		JUNUOLOG_ERROR("the hook module answered the stop command with an invalid reply");
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module answered the stop command with an invalid reply");
		return false;
	}
	if (!stopped)
	{
		JUNUOLOG_ERROR("the hook module reported that the AES hook was not restored");
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module reported that the AES hook was not restored");
		return false;
	}
	return true;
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
	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, m_processId);
	if (process == nullptr)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to open WeChat (%1)").arg(GetLastError());
		return false;
	}
	QString imageName;
	const bool isWeChat = IsWeChatProcess(process, &imageName);
	CloseHandle(process);
	if (!isWeChat)
	{
		JUNUOLOG_ERROR("refusing to inject the hook module into '{}' (pid {})", imageName.toStdString(), m_processId);
		if (errorMessage)
			*errorMessage = QStringLiteral("Refusing to inject the hook module into %1; Weixin.exe is expected")
			                    .arg(imageName.isEmpty() ? QStringLiteral("the target process") : imageName);
		return false;
	}
	std::string failure;
	const std::wstring modulePath = QDir::toNativeSeparators(moduleInfo.absoluteFilePath()).toStdWString();
	if (!junuo::base::process::InjectDll(m_processId, modulePath, &failure))
	{
		if (errorMessage)
			*errorMessage = QString::fromStdString(failure);
		return false;
	}
	return true;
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
					DWORD ignored = 0;
					GetOverlappedResult(m_pipe, &overlapped, &ignored, TRUE);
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
	return hookipc::ReadExactTimed(m_pipe, m_event, static_cast<std::uint8_t *>(buffer), size, timeoutMs);
}

bool JHookSession::writeExact(const void *buffer, DWORD size, DWORD timeoutMs)
{
	if (m_pipe == INVALID_HANDLE_VALUE || m_event == nullptr)
		return false;
	return hookipc::WriteExactTimed(m_pipe, m_event, static_cast<const std::uint8_t *>(buffer), size, timeoutMs);
}
