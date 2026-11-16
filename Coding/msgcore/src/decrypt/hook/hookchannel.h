#pragma once

#include <windows.h>

#include <QString>

#include <cstdint>
#include <string>

#include "decrypt/hook/hooktarget.h"
#include "decrypt/hook/pipechannel.h"

class JHookChannel
{
public:
	explicit JHookChannel(std::uint32_t processId);
	~JHookChannel();
	JHookChannel(const JHookChannel &) = delete;
	JHookChannel &operator=(const JHookChannel &) = delete;
	bool create(SECURITY_ATTRIBUTES *attributes);
	bool accept(DWORD timeoutMs);
	bool start(const JHookTarget &target, const std::string &journalName, const std::string &eventName, QString *errorMessage);
	void stop();

private:
	std::uint32_t m_processId;
	JHookPipe m_pipe;
};
