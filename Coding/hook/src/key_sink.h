#pragma once

#include <windows.h>

#include <cstddef>

class JKeySink
{
public:
	bool connect(const wchar_t *pipeName, int attempts);
	void send(const unsigned char *key, std::size_t size);
	void close();

private:
	HANDLE m_pipe = INVALID_HANDLE_VALUE;
	CRITICAL_SECTION m_lock{};
	bool m_lockReady = false;
};
