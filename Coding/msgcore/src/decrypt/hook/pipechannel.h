#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

class JHookPipe
{
public:
	JHookPipe() = default;
	~JHookPipe();
	JHookPipe(const JHookPipe &) = delete;
	JHookPipe &operator=(const JHookPipe &) = delete;
	bool create(const std::wstring &name, SECURITY_ATTRIBUTES *attributes);
	bool accept(DWORD timeoutMs);
	bool readFrame(std::vector<std::uint8_t> &payload, DWORD timeoutMs);
	bool writeFrame(const std::vector<std::uint8_t> &payload, DWORD timeoutMs);
	bool connected() const;
	std::uint32_t clientProcessId() const;
	void disconnectClient();
	void close();

private:
	bool readExact(void *buffer, DWORD size, DWORD timeoutMs);
	bool writeExact(const void *buffer, DWORD size, DWORD timeoutMs);
	HANDLE m_pipe = INVALID_HANDLE_VALUE;
	HANDLE m_event = nullptr;
};
