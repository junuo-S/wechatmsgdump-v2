#include "aeshook.h"

#include <tlhelp32.h>

#include <cstring>

static constexpr std::uint8_t kStubCode[] = {
    0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0x4C, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x28, 0x4C, 0x89, 0x44, 0x24, 0x30, 0xFF, 0x15, 0x1F, 0x00, 0x00, 0x00,
    0x48, 0x8B, 0x4C, 0x24, 0x20, 0x48, 0x8B, 0x54, 0x24, 0x28, 0x4C, 0x8B, 0x44, 0x24, 0x30, 0x48, 0x83, 0xC4, 0x38, 0xFF, 0x25, 0x0E, 0x00, 0x00, 0x00,
};

static constexpr std::size_t kStubEntryOffset = 0x38;
static constexpr std::size_t kStubTrampolineOffset = 0x40;
static constexpr std::size_t kStubSize = 0x100;
static constexpr std::chrono::milliseconds kDrainTimeout{2000};

static_assert(sizeof(kStubCode) <= kStubEntryOffset, "stub code overlaps its target slots");

static std::vector<DWORD> SnapshotThreadIds()
{
	std::vector<DWORD> ids;
	const DWORD processId = GetCurrentProcessId();
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return ids;
	THREADENTRY32 entry{};
	entry.dwSize = sizeof(entry);
	if (Thread32First(snapshot, &entry))
	{
		do
		{
			if (entry.th32OwnerProcessID == processId)
				ids.push_back(entry.th32ThreadID);
		} while (Thread32Next(snapshot, &entry));
	}
	CloseHandle(snapshot);
	return ids;
}

class JThreadFreeze
{
public:
	~JThreadFreeze()
	{
		Resume();
	}
	void Suspend(std::string &error)
	{
		const std::vector<DWORD> ids = SnapshotThreadIds();
		if (ids.empty())
		{
			error = "thread snapshot failed";
			return;
		}
		m_threads.reserve(ids.size());
		const DWORD currentThread = GetCurrentThreadId();
		for (const DWORD id : ids)
		{
			if (id == currentThread)
				continue;
			HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, id);
			if (thread == nullptr)
			{
				error = "a thread cannot be opened for suspension";
				Resume();
				return;
			}
			if (SuspendThread(thread) == static_cast<DWORD>(-1))
			{
				CloseHandle(thread);
				error = "a thread cannot be suspended";
				Resume();
				return;
			}
			m_threads.push_back(thread);
		}
		if (error.empty())
			m_complete = true;
	}
	bool complete() const
	{
		return m_complete;
	}
	void Relocate(BYTE *region, std::size_t size, BYTE *replacement)
	{
		for (HANDLE thread : m_threads)
		{
			CONTEXT context{};
			context.ContextFlags = CONTEXT_CONTROL;
			if (!GetThreadContext(thread, &context))
				continue;
			const BYTE *instruction = reinterpret_cast<const BYTE *>(context.Rip);
			if (instruction < region || instruction >= region + size)
				continue;
			context.Rip = reinterpret_cast<DWORD64>(replacement + (instruction - region));
			SetThreadContext(thread, &context);
		}
	}
	void Resume()
	{
		for (HANDLE thread : m_threads)
		{
			ResumeThread(thread);
			CloseHandle(thread);
		}
		m_threads.clear();
		m_complete = false;
	}

private:
	std::vector<HANDLE> m_threads;
	bool m_complete = false;
};

JAesHook &JAesHook::instance()
{
	static JAesHook s_instance;
	return s_instance;
}

JAesHook::~JAesHook() = default;

static void __cdecl InvokeKeyCallback(JAesHook::KeyCallback callback, void *context, const unsigned char *userKey)
{
	__try
	{
		callback(context, userKey);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

void __cdecl JAesHook::onEnter(const unsigned char *userKey, int bits, void *aesKey)
{
	__try
	{
		onEnterGuarded(userKey, bits, aesKey);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

void __cdecl JAesHook::onEnterGuarded(const unsigned char *userKey, int bits, void *aesKey)
{
	(void)aesKey;
	JAesHook &hook = instance();
	if (bits != 256 || userKey == nullptr)
		return;
	const KeyCallback callback = hook.m_callback.load(std::memory_order_acquire);
	if (callback == nullptr)
		return;
	void *context = hook.m_context.load(std::memory_order_acquire);
	{
		std::lock_guard<std::mutex> lock(hook.m_gateMutex);
		if (!hook.m_capturing.load(std::memory_order_acquire))
			return;
		++hook.m_gateActive;
	}
	InvokeKeyCallback(callback, context, userKey);
	{
		std::lock_guard<std::mutex> lock(hook.m_gateMutex);
		--hook.m_gateActive;
		if (hook.m_gateActive == 0)
			hook.m_gateIdle.notify_all();
	}
}

void JAesHook::setCapturing(bool enabled)
{
	m_capturing.store(enabled, std::memory_order_release);
}

bool JAesHook::waitForIdle(std::chrono::milliseconds timeout)
{
	std::unique_lock<std::mutex> lock(m_gateMutex);
	return m_gateIdle.wait_for(lock, timeout, [this]() { return m_gateActive == 0; });
}

bool JAesHook::install(std::uint64_t rva, const std::vector<std::uint8_t> &prologue, KeyCallback callback, void *context, std::string &error)
{
	if (callback == nullptr || context == nullptr)
	{
		error = "key callback is not available";
		return false;
	}
	std::lock_guard<std::mutex> lock(m_mutex);
	m_callback.store(callback, std::memory_order_release);
	m_context.store(context, std::memory_order_release);
	if (m_installed.load(std::memory_order_acquire))
	{
		if (entryPatched())
			return true;
		m_installed.store(false, std::memory_order_release);
	}
	if (!prepare(rva, prologue, error))
		return false;
	if (m_stub == nullptr && !buildStub(error))
		return false;
	if (!patchEntry(error))
		return false;
	m_installed.store(true, std::memory_order_release);
	return true;
}

bool JAesHook::restore()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_capturing.store(false, std::memory_order_release);
	if (!waitForIdle(kDrainTimeout))
		return false;
	if (!m_installed.load(std::memory_order_acquire) || m_target == nullptr)
		return true;
	if (std::memcmp(m_target, m_saved, sizeof(m_saved)) == 0)
	{
		m_installed.store(false, std::memory_order_release);
		return true;
	}
	BYTE patch[14] = {0xFF, 0x25, 0, 0, 0, 0};
	*reinterpret_cast<void **>(patch + 6) = m_stub;
	if (std::memcmp(m_target, patch, sizeof(patch)) != 0)
	{
		m_installed.store(false, std::memory_order_release);
		return true;
	}
	DWORD oldProtect = 0;
	if (!VirtualProtect(m_target, sizeof(m_saved), PAGE_EXECUTE_READWRITE, &oldProtect))
		return false;
	JThreadFreeze frozenThreads;
	std::string freezeError;
	frozenThreads.Suspend(freezeError);
	if (!frozenThreads.complete())
	{
		VirtualProtect(m_target, sizeof(m_saved), oldProtect, &oldProtect);
		return false;
	}
	frozenThreads.Relocate(m_target, sizeof(m_saved), m_trampoline);
	std::memcpy(m_target, m_saved, sizeof(m_saved));
	FlushInstructionCache(GetCurrentProcess(), m_target, sizeof(m_saved));
	frozenThreads.Resume();
	VirtualProtect(m_target, sizeof(m_saved), oldProtect, &oldProtect);
	if (std::memcmp(m_target, m_saved, sizeof(m_saved)) != 0)
		return false;
	m_installed.store(false, std::memory_order_release);
	return true;
}

bool JAesHook::prepare(std::uint64_t rva, const std::vector<std::uint8_t> &prologue, std::string &error)
{
	if (m_target != nullptr)
	{
		if (std::memcmp(m_target, m_saved, sizeof(m_saved)) != 0)
		{
			error = "AES entry changed";
			return false;
		}
		return true;
	}
	if (prologue.size() != sizeof(m_saved))
	{
		error = "invalid prologue length";
		return false;
	}
	HMODULE weixin = GetModuleHandleW(L"Weixin.dll");
	if (weixin == nullptr)
	{
		error = "Weixin.dll is not loaded";
		return false;
	}
	BYTE *target = reinterpret_cast<BYTE *>(weixin) + rva;
	MEMORY_BASIC_INFORMATION information{};
	if (VirtualQuery(target, &information, sizeof(information)) == 0 || information.State != MEM_COMMIT || (information.Protect & PAGE_GUARD) != 0 ||
	    (information.Protect & PAGE_NOACCESS) != 0)
	{
		error = "AES offset is not readable";
		return false;
	}
	if (std::memcmp(target, prologue.data(), prologue.size()) != 0)
	{
		error = "AES prologue mismatch";
		return false;
	}
	BYTE *trampoline = static_cast<BYTE *>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (trampoline == nullptr)
	{
		error = "trampoline allocation failed";
		return false;
	}
	std::memcpy(trampoline, target, sizeof(m_saved));
	trampoline[14] = 0xFF;
	trampoline[15] = 0x25;
	*reinterpret_cast<DWORD *>(trampoline + 16) = 0;
	*reinterpret_cast<void **>(trampoline + 20) = target + sizeof(m_saved);
	DWORD oldProtect = 0;
	if (!VirtualProtect(trampoline, 64, PAGE_EXECUTE_READ, &oldProtect))
	{
		VirtualFree(trampoline, 0, MEM_RELEASE);
		error = "trampoline protection failed";
		return false;
	}
	FlushInstructionCache(GetCurrentProcess(), trampoline, 64);
	m_target = target;
	std::memcpy(m_saved, target, sizeof(m_saved));
	m_trampoline = trampoline;
	return true;
}

bool JAesHook::buildStub(std::string &error)
{
	BYTE *stub = static_cast<BYTE *>(VirtualAlloc(nullptr, kStubSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
	if (stub == nullptr)
	{
		error = "stub allocation failed";
		return false;
	}
	std::memcpy(stub, kStubCode, sizeof(kStubCode));
	std::memset(stub + sizeof(kStubCode), 0xCC, kStubEntryOffset - sizeof(kStubCode));
	*reinterpret_cast<void **>(stub + kStubEntryOffset) = reinterpret_cast<void *>(&JAesHook::onEnter);
	*reinterpret_cast<void **>(stub + kStubTrampolineOffset) = m_trampoline;
	DWORD oldProtect = 0;
	if (!VirtualProtect(stub, kStubSize, PAGE_EXECUTE_READ, &oldProtect))
	{
		VirtualFree(stub, 0, MEM_RELEASE);
		error = "stub protection failed";
		return false;
	}
	FlushInstructionCache(GetCurrentProcess(), stub, kStubSize);
	m_stub = stub;
	return true;
}

bool JAesHook::entryPatched() const
{
	if (m_target == nullptr || m_stub == nullptr)
		return false;
	BYTE patch[14] = {0xFF, 0x25, 0, 0, 0, 0};
	*reinterpret_cast<void **>(patch + 6) = m_stub;
	return std::memcmp(m_target, patch, sizeof(patch)) == 0;
}

bool JAesHook::patchEntry(std::string &error)
{
	if (std::memcmp(m_target, m_saved, sizeof(m_saved)) != 0)
	{
		error = "AES entry changed";
		return false;
	}
	DWORD oldProtect = 0;
	if (!VirtualProtect(m_target, sizeof(m_saved), PAGE_EXECUTE_READWRITE, &oldProtect))
	{
		error = "AES entry is not writable";
		return false;
	}
	BYTE patch[14] = {0xFF, 0x25, 0, 0, 0, 0};
	*reinterpret_cast<void **>(patch + 6) = m_stub;
	JThreadFreeze frozenThreads;
	std::string freezeError;
	frozenThreads.Suspend(freezeError);
	if (!frozenThreads.complete())
	{
		VirtualProtect(m_target, sizeof(m_saved), oldProtect, &oldProtect);
		error = "threads cannot be frozen: " + freezeError;
		return false;
	}
	frozenThreads.Relocate(m_target, sizeof(m_saved), m_trampoline);
	std::memcpy(m_target, patch, sizeof(patch));
	FlushInstructionCache(GetCurrentProcess(), m_target, sizeof(m_saved));
	frozenThreads.Resume();
	VirtualProtect(m_target, sizeof(m_saved), oldProtect, &oldProtect);
	return true;
}
