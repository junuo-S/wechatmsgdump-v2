#pragma once

#include <windows.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>

#include "hook_protocol.h"

class JAesHook;

class JHookService
{
public:
	explicit JHookService(HMODULE module);
	~JHookService();
	JHookService(const JHookService &) = delete;
	JHookService &operator=(const JHookService &) = delete;
	void run();

private:
	static void __cdecl appendKey(void *context, const std::uint8_t *key);
	static DWORD WINAPI watchdogEntry(void *context);
	bool startCapture(const hookipc::StartRequest &request, std::string &error);
	bool stopCapture();
	bool stopCaptureLocked();
	bool stopCaptureIfGeneration(std::uint64_t generation);
	bool attachJournal(const std::wstring &journalName, const std::wstring &eventName, std::string &error);
	void detachJournal();
	void wipeJournal();
	void armWatchdog(std::chrono::milliseconds timeout, std::uint64_t generation);
	void disarmWatchdog();
	void stopWatchdog();
	void watchdogLoop();
	void serve(HANDLE pipe);
	void unload();

	HMODULE m_module;
	JAesHook &m_hook;
	std::atomic<hookipc::KeyJournal *> m_journal{nullptr};
	std::atomic<HANDLE> m_event{nullptr};
	std::mutex m_captureMutex;
	bool m_capturing = false;
	std::uint64_t m_captureGeneration = 0;
	std::atomic<bool> m_restorePending{false};
	HANDLE m_watchdogThread = nullptr;
	std::mutex m_watchdogMutex;
	std::condition_variable m_watchdogCondition;
	bool m_watchdogQuit = false;
	bool m_watchdogArmed = false;
	std::uint64_t m_watchdogGeneration = 0;
	std::chrono::steady_clock::time_point m_watchdogDeadline;
};
