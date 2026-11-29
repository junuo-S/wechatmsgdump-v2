#pragma once

#include <windows.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class JAesHook
{
public:
	using KeyCallback = void (*)(void *context, const std::uint8_t *key);
	static JAesHook &instance();
	~JAesHook();
	JAesHook(const JAesHook &) = delete;
	JAesHook &operator=(const JAesHook &) = delete;
	bool install(std::uint64_t rva, const std::vector<std::uint8_t> &prologue, KeyCallback callback, void *context, std::string &error);
	void setCapturing(bool enabled);
	bool waitForIdle(std::chrono::milliseconds timeout);
	bool restore();

private:
	JAesHook() = default;
	static void __cdecl onEnter(const unsigned char *userKey, int bits, void *aesKey);
	static void __cdecl onEnterGuarded(const unsigned char *userKey, int bits, void *aesKey);
	bool prepare(std::uint64_t rva, const std::vector<std::uint8_t> &prologue, std::string &error);
	bool buildStub(std::string &error);
	bool patchEntry(std::string &error);
	bool entryPatched() const;

	std::mutex m_mutex;
	std::atomic<KeyCallback> m_callback{nullptr};
	std::atomic<void *> m_context{nullptr};
	std::atomic<bool> m_capturing{false};
	std::atomic<bool> m_installed{false};
	std::mutex m_gateMutex;
	std::condition_variable m_gateIdle;
	int m_gateActive = 0;
	BYTE *m_target = nullptr;
	BYTE m_saved[14]{};
	BYTE *m_trampoline = nullptr;
	BYTE *m_stub = nullptr;
};
