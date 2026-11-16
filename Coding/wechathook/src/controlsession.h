#pragma once

#include <windows.h>

#include <cstdint>

#include "hook_ipc.h"

class JHookService;

class JControlSession
{
public:
	JControlSession(HANDLE pipe, JHookService &service);
	~JControlSession();
	JControlSession(const JControlSession &) = delete;
	JControlSession &operator=(const JControlSession &) = delete;
	bool serve();

private:
	bool handleStart(hookipc::Reader &reader, std::int32_t sequenceId);
	bool handleStop(hookipc::Reader &reader, std::int32_t sequenceId);
	HANDLE m_pipe;
	JHookService &m_service;
};
