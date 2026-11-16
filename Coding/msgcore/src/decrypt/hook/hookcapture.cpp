#include "decrypt/hook/hookcapture.h"

#include <windows.h>

#include <QCoreApplication>
#include <QDir>

#include "decrypt/hook/captureconfig.h"
#include "decrypt/hook/capturemonitor.h"
#include "decrypt/hook/hookchannel.h"
#include "decrypt/hook/injector.h"
#include "decrypt/hook/ipcsecurity.h"
#include "decrypt/hook/keyjournalreader.h"
#include "hook_ipc.h"

static constexpr DWORD gs_connectTimeoutMs = 15000;

static void SetFailure(JHookCaptureError &failure, CoreError code, const QString &message)
{
	failure.code = code;
	failure.message = message;
}

std::optional<JHookCaptureResult> JHookCapture::run(const JHookCaptureRequest &request, const JHookCaptureCallbacks &callbacks, JHookCaptureError *error) const
{
	JHookCaptureError ignored;
	JHookCaptureError &failure = error != nullptr ? *error : ignored;
	failure.code = CoreError::UnknownError;
	failure.message.clear();
	if (request.environment.pid == 0 || request.environment.version != WeChatVersion::V4Version)
	{
		SetFailure(failure, CoreError::ProcessNotFound, QStringLiteral("WeChat 4.x is not running"));
		return std::nullopt;
	}
	JLocalIpcSecurity security;
	if (!security.valid())
	{
		SetFailure(failure, CoreError::HookUnavailable, QStringLiteral("Failed to build the local security descriptor"));
		return std::nullopt;
	}
	JKeyJournalReader journal;
	QString message;
	if (!journal.create(security.attributes(), &message))
	{
		SetFailure(failure, CoreError::HookUnavailable, message);
		return std::nullopt;
	}
	JHookChannel channel(request.environment.pid);
	if (!channel.create(security.attributes()))
	{
		SetFailure(failure, CoreError::HookUnavailable, QStringLiteral("Failed to create the hook channel (%1)").arg(GetLastError()));
		return std::nullopt;
	}
	const QString modulePath = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("wechathook.dll"));
	if (!JProcessInjector::inject(request.environment.pid, modulePath, &message))
	{
		SetFailure(failure, CoreError::HookUnavailable, message);
		return std::nullopt;
	}
	if (!channel.accept(gs_connectTimeoutMs))
	{
		SetFailure(failure, CoreError::HookUnavailable, QStringLiteral("The hook module did not connect"));
		return std::nullopt;
	}
	if (!channel.start(request.target, journal.journalName(), journal.eventName(), &message))
	{
		SetFailure(failure, CoreError::HookUnavailable, message);
		return std::nullopt;
	}
	HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, request.environment.pid);
	const JCaptureConfig captureConfig = JCaptureConfig::load();
	JCaptureMonitorConfig monitorConfig;
	monitorConfig.dataPath = request.environment.dataPath;
	monitorConfig.idleTimeoutMs = request.idleTimeoutMs;
	monitorConfig.settleMs = captureConfig.settleMs;
	monitorConfig.minMatched = captureConfig.minMatched;
	JHookCaptureError monitorFailure;
	JCaptureMonitor monitor(monitorConfig, callbacks);
	const bool complete = monitor.run(journal, process, monitorFailure);
	channel.stop();
	if (process != nullptr)
		CloseHandle(process);
	if (!complete)
	{
		if (monitorFailure.code != CoreError::UnknownError)
			failure = monitorFailure;
		else
		{
			QString text;
			if (monitor.matchedCount() > 0)
			{
				text = QStringLiteral("Captured keys for %1 of %2 databases before the capture timed out.")
				           .arg(monitor.matchedCount())
				           .arg(monitor.databaseCount());
			}
			else if (monitor.hasDataPath())
				text = QStringLiteral("No database key was captured. Restart WeChat and sign in while the capture is running.");
			else
				text = QStringLiteral("The WeChat data directory was not found. Sign in to WeChat and try again.");
			SetFailure(failure, CoreError::KeyUnavailable, text);
		}
		return std::nullopt;
	}
	JHookCaptureResult result;
	result.dataPath = monitor.dataPath();
	result.keys = monitor.takeKeys();
	journal.wipe();
	return result;
}
