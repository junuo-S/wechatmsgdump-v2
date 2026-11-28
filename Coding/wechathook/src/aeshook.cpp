#include "aeshook.h"

#include <cstring>

static constexpr std::uint8_t kStubCode[] = {
    0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0x4C, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x28, 0x4C, 0x89, 0x44, 0x24, 0x30, 0xFF, 0x15, 0x1F, 0x00, 0x00, 0x00,
    0x48, 0x8B, 0x4C, 0x24, 0x20, 0x48, 0x8B, 0x54, 0x24, 0x28, 0x4C, 0x8B, 0x44, 0x24, 0x30, 0x48, 0x83, 0xC4, 0x38, 0xFF, 0x25, 0x0E, 0x00, 0x00, 0x00,
};

static constexpr std::size_t kStubEntryOffset = 0x38;
static constexpr std::size_t kStubTrampolineOffset = 0x40;
static constexpr std::size_t kStubSize = 0x100;

static_assert(sizeof(kStubCode) <= kStubEntryOffset, "stub code overlaps its target slots");

JAesHook &JAesHook::instance()
{
	static JAesHook s_instance;
	return s_instance;
}

JAesHook::~JAesHook() = default;

void __cdecl JAesHook::onEnter(const unsigned char *userKey, int bits, void *aesKey)
{
	(void)aesKey;
	JAesHook &hook = instance();
	if (bits != 256 || userKey == nullptr || !hook.m_capturing.load(std::memory_order_acquire))
		return;
	const KeyCallback callback = hook.m_callback.load(std::memory_order_acquire);
	if (callback == nullptr)
		return;
	void *context = hook.m_context.load(std::memory_order_acquire);
	hook.m_active.fetch_add(1, std::memory_order_acq_rel);
	if (hook.m_capturing.load(std::memory_order_acquire))
		callback(context, userKey);
	hook.m_active.fetch_sub(1, std::memory_order_acq_rel);
}

void JAesHook::setCapturing(bool enabled)
{
	m_capturing.store(enabled, std::memory_order_release);
}

void JAesHook::waitForIdle()
{
	for (int attempt = 0; attempt < 200 && m_active.load(std::memory_order_acquire) != 0; ++attempt)
		Sleep(1);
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

void JAesHook::restore()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_capturing.store(false, std::memory_order_release);
	waitForIdle();
	if (!m_installed.load(std::memory_order_acquire) || m_target == nullptr)
		return;
	if (std::memcmp(m_target, m_saved, sizeof(m_saved)) == 0)
	{
		m_installed.store(false, std::memory_order_release);
		return;
	}
	BYTE patch[14] = {0xFF, 0x25, 0, 0, 0, 0};
	*reinterpret_cast<void **>(patch + 6) = m_stub;
	if (std::memcmp(m_target, patch, sizeof(patch)) != 0)
	{
		m_installed.store(false, std::memory_order_release);
		return;
	}
	DWORD oldProtect = 0;
	if (!VirtualProtect(m_target, sizeof(m_saved), PAGE_EXECUTE_READWRITE, &oldProtect))
		return;
	std::memcpy(m_target, m_saved, sizeof(m_saved));
	VirtualProtect(m_target, sizeof(m_saved), oldProtect, &oldProtect);
	FlushInstructionCache(GetCurrentProcess(), m_target, sizeof(m_saved));
	m_installed.store(false, std::memory_order_release);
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
	std::memcpy(m_target, patch, sizeof(patch));
	VirtualProtect(m_target, sizeof(m_saved), oldProtect, &oldProtect);
	FlushInstructionCache(GetCurrentProcess(), m_target, sizeof(m_saved));
	return true;
}
