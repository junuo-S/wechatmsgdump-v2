#include "capturetimer.h"

JCaptureTimer::JCaptureTimer(std::function<void()> onTimeout) : m_onTimeout(std::move(onTimeout))
{
	m_thread = CreateThread(nullptr, 0, &JCaptureTimer::threadEntry, this, 0, nullptr);
}

JCaptureTimer::~JCaptureTimer()
{
	stop();
}

void JCaptureTimer::arm(std::chrono::milliseconds timeout)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_thread == nullptr)
		return;
	m_armed = true;
	m_deadline = std::chrono::steady_clock::now() + timeout;
	m_condition.notify_all();
}

void JCaptureTimer::disarm()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_armed = false;
	m_condition.notify_all();
}

void JCaptureTimer::stop()
{
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_quit = true;
		m_armed = false;
	}
	m_condition.notify_all();
	if (m_thread != nullptr)
	{
		WaitForSingleObject(m_thread, INFINITE);
		CloseHandle(m_thread);
		m_thread = nullptr;
	}
}

DWORD WINAPI JCaptureTimer::threadEntry(void *context)
{
	static_cast<JCaptureTimer *>(context)->loop();
	return 0;
}

void JCaptureTimer::loop()
{
	std::unique_lock<std::mutex> lock(m_mutex);
	for (;;)
	{
		m_condition.wait(lock, [this]() { return m_quit || m_armed; });
		if (m_quit)
			return;
		const std::chrono::steady_clock::time_point deadline = m_deadline;
		if (m_condition.wait_until(lock, deadline, [this, deadline]() { return m_quit || !m_armed || m_deadline != deadline; }))
			continue;
		m_armed = false;
		lock.unlock();
		m_onTimeout();
		lock.lock();
	}
}
