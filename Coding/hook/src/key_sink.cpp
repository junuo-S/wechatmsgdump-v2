#include "key_sink.h"

#include <cstdint>

static constexpr std::uint32_t gs_messageMagic = 0x574B4559;

struct KeyMessage
{
	std::uint32_t magic;
	std::uint32_t size;
	unsigned char key[32];
};

bool JKeySink::connect(const wchar_t *pipeName, int attempts)
{
	if (!m_lockReady)
	{
		InitializeCriticalSection(&m_lock);
		m_lockReady = true;
	}
	for (int attempt = 0; attempt < attempts && m_pipe == INVALID_HANDLE_VALUE; ++attempt)
	{
		m_pipe = CreateFileW(pipeName, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
		if (m_pipe == INVALID_HANDLE_VALUE)
			Sleep(100);
	}
	return m_pipe != INVALID_HANDLE_VALUE;
}

void JKeySink::send(const unsigned char *key, std::size_t size)
{
	if (!key || size != 32 || m_pipe == INVALID_HANDLE_VALUE)
		return;
	KeyMessage message{};
	message.magic = gs_messageMagic;
	message.size = sizeof(message.key);
	CopyMemory(message.key, key, sizeof(message.key));
	EnterCriticalSection(&m_lock);
	DWORD written = 0;
	WriteFile(m_pipe, &message, sizeof(message), &written, nullptr);
	LeaveCriticalSection(&m_lock);
}

void JKeySink::close()
{
	if (m_pipe != INVALID_HANDLE_VALUE)
	{
		CloseHandle(m_pipe);
		m_pipe = INVALID_HANDLE_VALUE;
	}
	if (m_lockReady)
	{
		DeleteCriticalSection(&m_lock);
		m_lockReady = false;
	}
}
