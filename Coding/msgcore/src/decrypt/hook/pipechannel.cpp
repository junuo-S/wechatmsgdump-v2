#include "decrypt/hook/pipechannel.h"

#include <cstdint>
#include <vector>

#include "hook_ipc.h"

JHookPipe::~JHookPipe()
{
	close();
}

bool JHookPipe::create(const std::wstring &name, SECURITY_ATTRIBUTES *attributes)
{
	close();
	m_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (m_event == nullptr)
		return false;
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

bool JHookPipe::accept(DWORD timeoutMs)
{
	if (m_pipe == INVALID_HANDLE_VALUE || m_event == nullptr)
		return false;
	OVERLAPPED overlapped{};
	overlapped.hEvent = m_event;
	ResetEvent(m_event);
	const BOOL started = ConnectNamedPipe(m_pipe, &overlapped);
	if (started)
		return true;
	const DWORD error = GetLastError();
	if (error == ERROR_PIPE_CONNECTED)
		return true;
	if (error != ERROR_IO_PENDING)
		return false;
	if (WaitForSingleObject(m_event, timeoutMs) != WAIT_OBJECT_0)
	{
		CancelIoEx(m_pipe, &overlapped);
		WaitForSingleObject(m_event, 5000);
		return false;
	}
	DWORD transferred = 0;
	return GetOverlappedResult(m_pipe, &overlapped, &transferred, FALSE) != FALSE;
}

bool JHookPipe::readFrame(std::vector<std::uint8_t> &payload, DWORD timeoutMs)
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

bool JHookPipe::writeFrame(const std::vector<std::uint8_t> &payload, DWORD timeoutMs)
{
	const std::vector<std::uint8_t> frame = hookipc::Frame(payload);
	return writeExact(frame.data(), static_cast<DWORD>(frame.size()), timeoutMs);
}

bool JHookPipe::connected() const
{
	return m_pipe != INVALID_HANDLE_VALUE;
}

std::uint32_t JHookPipe::clientProcessId() const
{
	if (m_pipe == INVALID_HANDLE_VALUE)
		return 0;
	ULONG processId = 0;
	if (!GetNamedPipeClientProcessId(m_pipe, &processId))
		return 0;
	return static_cast<std::uint32_t>(processId);
}

void JHookPipe::disconnectClient()
{
	if (m_pipe != INVALID_HANDLE_VALUE)
		DisconnectNamedPipe(m_pipe);
}

void JHookPipe::close()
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

bool JHookPipe::readExact(void *buffer, DWORD size, DWORD timeoutMs)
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
				WaitForSingleObject(m_event, 5000);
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

bool JHookPipe::writeExact(const void *buffer, DWORD size, DWORD timeoutMs)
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
				WaitForSingleObject(m_event, 5000);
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
