#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

#include "hook_ipc.h"

class JKeySink
{
public:
	JKeySink() = default;
	~JKeySink();
	JKeySink(const JKeySink &) = delete;
	JKeySink &operator=(const JKeySink &) = delete;
	bool attach(const std::wstring &journalName, const std::wstring &eventName, std::string &error);
	void append(const std::uint8_t *key);
	void wipe();
	void detach();

private:
	HANDLE m_event = nullptr;
	hookipc::KeyJournal *m_journal = nullptr;
};
