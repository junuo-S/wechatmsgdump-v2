#pragma once

#include <windows.h>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>

class JCaptureTimer
{
public:
	explicit JCaptureTimer(std::function<void()> onTimeout);
	~JCaptureTimer();
	JCaptureTimer(const JCaptureTimer &) = delete;
	JCaptureTimer &operator=(const JCaptureTimer &) = delete;
	void arm(std::chrono::milliseconds timeout);
	void disarm();
	void stop();

private:
	static DWORD WINAPI threadEntry(void *context);
	void loop();
	std::function<void()> m_onTimeout;
	std::mutex m_mutex;
	std::condition_variable m_condition;
	bool m_quit = false;
	bool m_armed = false;
	std::chrono::steady_clock::time_point m_deadline;
	HANDLE m_thread = nullptr;
};
