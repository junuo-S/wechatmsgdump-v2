#include "hookservice.h"

#include <chrono>
#include <vector>

#include "aeshook.h"
#include "controlsession.h"
#include "hook_ipc.h"

static constexpr std::chrono::milliseconds kCaptureHardTimeout{180000};
static constexpr DWORD kPipeRetryMs = 500;
static constexpr DWORD kUnloadGraceMs = 500;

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

JHookService::JHookService(HMODULE module) : m_module(module), m_hook(JAesHook::instance()), m_timer([this]() { stopCapture(); })
{
}

JHookService::~JHookService()
{
	stopCapture();
	m_timer.stop();
	m_sink.detach();
}

void JHookService::run()
{
	const std::wstring pipeName = hookipc::PipeName(GetCurrentProcessId());
	for (;;)
	{
		HANDLE pipe = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
		if (pipe == INVALID_HANDLE_VALUE)
		{
			Sleep(kPipeRetryMs);
			continue;
		}
		{
			JControlSession session(pipe, *this);
			session.serve();
		}
		stopCapture();
		unload();
		return;
	}
}

bool JHookService::startCapture(const hookipc::StartRequest &request, std::string &error)
{
	std::lock_guard<std::mutex> lock(m_captureMutex);
	m_timer.disarm();
	if (m_capturing)
		stopCaptureLocked();
	const std::wstring journalName = Utf8ToWide(request.journalName);
	const std::wstring eventName = Utf8ToWide(request.eventName);
	if (journalName.empty() || eventName.empty())
	{
		error = "invalid key journal names";
		return false;
	}
	if (!m_sink.attach(journalName, eventName, error))
		return false;
	if (!m_hook.install(static_cast<std::uint64_t>(request.aesRva), request.prologue, &m_sink, error))
	{
		m_sink.detach();
		return false;
	}
	m_hook.setCapturing(true);
	m_capturing = true;
	m_timer.arm(kCaptureHardTimeout);
	return true;
}

void JHookService::stopCapture()
{
	std::lock_guard<std::mutex> lock(m_captureMutex);
	m_timer.disarm();
	stopCaptureLocked();
}

void JHookService::stopCaptureLocked()
{
	m_hook.setCapturing(false);
	m_hook.restore();
	if (!m_capturing)
		return;
	m_sink.wipe();
	m_sink.detach();
	m_capturing = false;
}

void JHookService::unload()
{
	m_timer.stop();
	m_sink.detach();
	Sleep(kUnloadGraceMs);
	FreeLibraryAndExitThread(m_module, 0);
}
