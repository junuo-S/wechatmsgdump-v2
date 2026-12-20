#include "hookservice.h"

#include <vector>

#include "aeshook.h"

static constexpr std::chrono::milliseconds gs_captureTimeout{180000};
static constexpr std::chrono::milliseconds gs_drainTimeout{2000};
static constexpr DWORD gs_pipeRetryMs = 500;
static constexpr DWORD gs_unloadGraceMs = 500;
static constexpr DWORD gs_restoreRetryMs = 100;
static constexpr int gs_restoreAttempts = 3;
static constexpr DWORD gs_connectDeadlineMs = 30000;

static std::wstring Utf8ToWide(const std::string &text)
{
	if (text.empty())
		return std::wstring();
	const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
	if (length <= 0)
		return std::wstring();
	std::wstring result(static_cast<std::size_t>(length), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), length);
	return result;
}

JHookService::JHookService(HMODULE module)
    : m_module(module)
    , m_hook(JAesHook::instance())
{
	m_watchdogThread = CreateThread(nullptr, 0, &JHookService::watchdogEntry, this, 0, nullptr);
}

JHookService::~JHookService()
{
	stopWatchdog();
	stopCapture();
	detachJournal(!m_restorePending.load(std::memory_order_acquire));
}

void JHookService::run()
{
	const std::wstring pipeName = hookipc::PipeName(GetCurrentProcessId());
	const ULONGLONG deadline = GetTickCount64() + gs_connectDeadlineMs;
	for (;;)
	{
		HANDLE pipe = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
		if (pipe != INVALID_HANDLE_VALUE)
		{
			serve(pipe);
			CloseHandle(pipe);
			break;
		}
		if (GetTickCount64() >= deadline)
			unload();
		Sleep(gs_pipeRetryMs);
	}
	stopCapture();
	unload();
}

void JHookService::serve(HANDLE pipe)
{
	for (;;)
	{
		std::vector<std::uint8_t> frame;
		if (!hookipc::ReadBlockingFrame(pipe, frame))
			return;
		hookipc::Reader reader(frame.data(), frame.size());
		std::string name;
		hookipc::MessageType type = hookipc::MessageType::Call;
		std::int32_t sequenceId = 0;
		if (!reader.message(name, type, sequenceId) || type != hookipc::MessageType::Call)
			return;
		if (name == "start")
		{
			hookipc::StartRequest request;
			if (!hookipc::DecodeStartCall(reader, request))
				return;
			std::string error;
			const bool ok = startCapture(request, error);
			if (!hookipc::WriteBlockingFrame(pipe, hookipc::EncodeStartReply(sequenceId, ok, error)))
				return;
			continue;
		}
		if (name == "stop")
		{
			if (!hookipc::DecodeStopCall(reader))
				return;
			const bool stopped = stopCapture();
			if (!hookipc::WriteBlockingFrame(pipe, hookipc::EncodeStopReply(sequenceId, stopped)))
				return;
			continue;
		}
		return;
	}
}

bool JHookService::startCapture(const hookipc::StartRequest &request, std::string &error)
{
	std::lock_guard<std::mutex> lock(m_captureMutex);
	disarmWatchdog();
	if (m_capturing)
		stopCaptureLocked();
	if (m_restorePending.load(std::memory_order_acquire))
	{
		if (!m_hook.restore())
		{
			error = "AES hook restore is still pending";
			return false;
		}
		m_restorePending.store(false, std::memory_order_release);
	}
	const std::wstring journalName = Utf8ToWide(request.journalName);
	const std::wstring eventName = Utf8ToWide(request.eventName);
	if (journalName.empty() || eventName.empty())
	{
		error = "invalid key journal names";
		return false;
	}
	if (!attachJournal(journalName, eventName, error))
		return false;
	if (!m_hook.install(static_cast<std::uint64_t>(request.aesRva), request.prologue, &JHookService::appendKey, this, error))
	{
		detachJournal();
		return false;
	}
	m_hook.setCapturing(true);
	m_capturing = true;
	armWatchdog(gs_captureTimeout);
	return true;
}

bool JHookService::stopCapture()
{
	std::lock_guard<std::mutex> lock(m_captureMutex);
	disarmWatchdog();
	return stopCaptureLocked();
}

bool JHookService::stopCaptureLocked()
{
	m_hook.setCapturing(false);
	const bool idle = m_hook.waitForIdle(gs_drainTimeout);
	const bool restored = m_hook.restore();
	m_restorePending.store(!restored, std::memory_order_release);
	if (!m_capturing)
		return restored;
	const bool quiet = idle || restored;
	if (quiet)
		wipeJournal();
	detachJournal(quiet);
	m_capturing = false;
	return restored;
}

void __cdecl JHookService::appendKey(void *context, const std::uint8_t *key)
{
	JHookService &service = *static_cast<JHookService *>(context);
	hookipc::KeyJournal *journal = service.m_journal.load(std::memory_order_acquire);
	HANDLE event = service.m_event.load(std::memory_order_acquire);
	if (journal == nullptr || event == nullptr || key == nullptr)
		return;
	hookipc::JournalAppend(journal, key);
	SetEvent(event);
}

bool JHookService::attachJournal(const std::wstring &journalName, const std::wstring &eventName, std::string &error)
{
	detachJournal();
	HANDLE mapping = OpenFileMappingW(FILE_MAP_WRITE | FILE_MAP_READ, FALSE, journalName.c_str());
	if (mapping == nullptr)
	{
		error = "key journal is not available";
		return false;
	}
	void *view = MapViewOfFile(mapping, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, sizeof(hookipc::KeyJournal));
	CloseHandle(mapping);
	if (view == nullptr)
	{
		error = "key journal view is not available";
		return false;
	}
	hookipc::KeyJournal *journal = static_cast<hookipc::KeyJournal *>(view);
	if (!hookipc::JournalCompatible(journal))
	{
		UnmapViewOfFile(view);
		error = "key journal layout does not match";
		return false;
	}
	HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, eventName.c_str());
	if (event == nullptr)
	{
		UnmapViewOfFile(view);
		error = "key event is not available";
		return false;
	}
	m_journal.store(journal, std::memory_order_release);
	m_event.store(event, std::memory_order_release);
	return true;
}

void JHookService::wipeJournal()
{
	hookipc::KeyJournal *journal = m_journal.load(std::memory_order_acquire);
	if (journal != nullptr)
	{
		SecureZeroMemory(journal, sizeof(hookipc::KeyJournal));
		hookipc::JournalInitialize(journal);
	}
}

void JHookService::detachJournal(bool releaseMappings)
{
	hookipc::KeyJournal *journal = m_journal.exchange(nullptr, std::memory_order_acq_rel);
	if (journal != nullptr && releaseMappings)
		UnmapViewOfFile(journal);
	HANDLE event = m_event.exchange(nullptr, std::memory_order_acq_rel);
	if (event != nullptr && releaseMappings)
		CloseHandle(event);
}

void JHookService::armWatchdog(std::chrono::milliseconds timeout)
{
	std::lock_guard<std::mutex> lock(m_watchdogMutex);
	m_watchdogArmed = true;
	m_watchdogDeadline = std::chrono::steady_clock::now() + timeout;
	m_watchdogCondition.notify_all();
}

void JHookService::disarmWatchdog()
{
	std::lock_guard<std::mutex> lock(m_watchdogMutex);
	m_watchdogArmed = false;
	m_watchdogCondition.notify_all();
}

void JHookService::stopWatchdog()
{
	{
		std::lock_guard<std::mutex> lock(m_watchdogMutex);
		m_watchdogQuit = true;
		m_watchdogArmed = false;
	}
	m_watchdogCondition.notify_all();
	if (m_watchdogThread != nullptr)
	{
		WaitForSingleObject(m_watchdogThread, INFINITE);
		CloseHandle(m_watchdogThread);
		m_watchdogThread = nullptr;
	}
}

DWORD WINAPI JHookService::watchdogEntry(void *context)
{
	__try
	{
		static_cast<JHookService *>(context)->watchdogLoop();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
	return 0;
}

void JHookService::watchdogLoop()
{
	std::unique_lock<std::mutex> lock(m_watchdogMutex);
	for (;;)
	{
		m_watchdogCondition.wait(lock, [this]() { return m_watchdogQuit || m_watchdogArmed; });
		if (m_watchdogQuit)
			return;
		const std::chrono::steady_clock::time_point deadline = m_watchdogDeadline;
		if (m_watchdogCondition.wait_until(lock, deadline, [this, deadline]() { return m_watchdogQuit || !m_watchdogArmed || m_watchdogDeadline != deadline; }))
			continue;
		m_watchdogArmed = false;
		lock.unlock();
		stopCapture();
		lock.lock();
	}
}

void JHookService::unload()
{
	stopWatchdog();
	for (int attempt = 0; attempt < gs_restoreAttempts && m_restorePending.load(std::memory_order_acquire); ++attempt)
	{
		m_restorePending.store(!m_hook.restore(), std::memory_order_release);
		if (m_restorePending.load(std::memory_order_acquire))
			Sleep(gs_restoreRetryMs);
	}
	if (m_restorePending.load(std::memory_order_acquire))
		return;
	detachJournal();
	Sleep(gs_unloadGraceMs);
	FreeLibraryAndExitThread(m_module, 0);
}
