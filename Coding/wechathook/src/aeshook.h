#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class JKeySink;

class JAesHook
{
public:
	static JAesHook &instance();
	~JAesHook();
	JAesHook(const JAesHook &) = delete;
	JAesHook &operator=(const JAesHook &) = delete;
	bool install(std::uint64_t rva, const std::vector<std::uint8_t> &prologue, JKeySink *sink, std::string &error);
	void restore();
	void setCapturing(bool enabled);

private:
	JAesHook() = default;
	static void __cdecl onEnter(const unsigned char *userKey, int bits, void *aesKey);
	bool prepare(std::uint64_t rva, const std::vector<std::uint8_t> &prologue, std::string &error);
	bool buildStub(std::string &error);
	bool patchEntry(std::string &error);
	bool entryPatched() const;
	void waitForIdle();

	std::mutex m_mutex;
	std::atomic<JKeySink *> m_sink{nullptr};
	std::atomic<bool> m_capturing{false};
	std::atomic<bool> m_installed{false};
	std::atomic<int> m_active{0};
	BYTE *m_target = nullptr;
	BYTE m_saved[14]{};
	BYTE *m_trampoline = nullptr;
	BYTE *m_stub = nullptr;
};
