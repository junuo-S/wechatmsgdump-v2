#pragma once

#include <windows.h>

#include <mutex>
#include <string>

#include "capturetimer.h"
#include "keysink.h"

class JAesHook;

class JHookService
{
public:
	explicit JHookService(HMODULE module);
	~JHookService();
	JHookService(const JHookService &) = delete;
	JHookService &operator=(const JHookService &) = delete;
	void run();
	bool startCapture(const hookipc::StartRequest &request, std::string &error);
	void stopCapture();

private:
	void stopCaptureLocked();
	void unload();
	HMODULE m_module;
	JKeySink m_sink;
	JAesHook &m_hook;
	JCaptureTimer m_timer;
	std::mutex m_captureMutex;
	bool m_capturing = false;
};
