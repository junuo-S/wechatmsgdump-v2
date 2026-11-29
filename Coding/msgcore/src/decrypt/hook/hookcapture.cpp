#include "decrypt/hook/hookcapture.h"

#include <windows.h>
#include <sddl.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "decrypt/hook/capturemonitor.h"
#include "decrypt/hook/hooksession.h"

static constexpr DWORD gs_connectTimeoutMs = 15000;
static constexpr int gs_patchSize = 14;

struct CaptureTarget
{
	std::uint64_t aesRva = 0;
	QByteArray prologue;
};

class LocalIpcSecurity
{
public:
	LocalIpcSecurity();
	~LocalIpcSecurity();
	LocalIpcSecurity(const LocalIpcSecurity &) = delete;
	LocalIpcSecurity &operator=(const LocalIpcSecurity &) = delete;
	bool valid() const;
	SECURITY_ATTRIBUTES *attributes();

private:
	PSECURITY_DESCRIPTOR m_descriptor = nullptr;
	SECURITY_ATTRIBUTES m_attributes{};
};

LocalIpcSecurity::LocalIpcSecurity()
{
	HANDLE token = nullptr;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
		return;
	DWORD size = 0;
	GetTokenInformation(token, TokenUser, nullptr, 0, &size);
	bool initialized = false;
	if (size > 0)
	{
		std::vector<std::byte> buffer(size);
		if (GetTokenInformation(token, TokenUser, buffer.data(), size, &size))
		{
			const auto *user = reinterpret_cast<const TOKEN_USER *>(buffer.data());
			LPWSTR sidText = nullptr;
			if (ConvertSidToStringSidW(user->User.Sid, &sidText))
			{
				const std::wstring sddl = L"D:(A;;GA;;;SY)(A;;GA;;;" + std::wstring(sidText) + L")S:(ML;;NWNR;;;ME)";
				initialized = ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &m_descriptor, nullptr) != FALSE;
				LocalFree(sidText);
			}
		}
	}
	CloseHandle(token);
	if (initialized)
	{
		m_attributes.nLength = static_cast<DWORD>(sizeof(m_attributes));
		m_attributes.lpSecurityDescriptor = m_descriptor;
	}
}

LocalIpcSecurity::~LocalIpcSecurity()
{
	if (m_descriptor != nullptr)
		LocalFree(m_descriptor);
}

bool LocalIpcSecurity::valid() const
{
	return m_descriptor != nullptr;
}

SECURITY_ATTRIBUTES *LocalIpcSecurity::attributes()
{
	return m_descriptor != nullptr ? &m_attributes : nullptr;
}

static QByteArray DefaultPrologue()
{
	return QByteArray::fromHex("4883EC0848C7C0FFFFFFFF4885C9");
}

static std::optional<std::uint64_t> ParseOffset(const QJsonValue &value)
{
	if (value.isString())
	{
		bool ok = false;
		const std::uint64_t offset = value.toString().toULongLong(&ok, 0);
		if (ok && offset != 0)
			return offset;
		return std::nullopt;
	}
	if (value.isDouble())
	{
		const double offset = value.toDouble();
		if (offset >= 1.0 && offset <= 9007199254740991.0)
			return static_cast<std::uint64_t>(offset);
	}
	return std::nullopt;
}

static std::optional<CaptureTarget> ResolveTarget(const QString &versionText)
{
	if (versionText.isEmpty())
		return std::nullopt;
	QFile file(QStringLiteral(":/configs/offsetv4.json"));
	if (!file.open(QIODevice::ReadOnly))
		return std::nullopt;
	const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
	const QJsonValue entry = root.value(versionText);
	if (!entry.isObject())
		return std::nullopt;
	const QJsonObject object = entry.toObject();
	const std::optional<std::uint64_t> offset = ParseOffset(object.value(QStringLiteral("aes_set_encrypt_key")));
	if (!offset)
		return std::nullopt;
	CaptureTarget target;
	target.aesRva = *offset;
	target.prologue = DefaultPrologue();
	const QJsonValue prologue = object.value(QStringLiteral("prologue"));
	if (prologue.isString())
	{
		const QByteArray custom = QByteArray::fromHex(prologue.toString().toLatin1());
		if (custom.size() == gs_patchSize)
			target.prologue = custom;
	}
	return target;
}

static void SetFailure(JHookCaptureError &failure, CoreError code, const QString &message)
{
	failure.code = code;
	failure.message = message;
}

static void DescribeCaptureFailure(const JCaptureMonitor &monitor, const CoreError &code, const QString &message, JHookCaptureError &failure)
{
	if (!message.isEmpty())
	{
		SetFailure(failure, code, message);
		return;
	}
	if (monitor.matchedCount() > 0)
	{
		const QString text = QStringLiteral("Captured keys for %1 of %2 databases before the capture timed out.")
		                         .arg(monitor.matchedCount())
		                         .arg(monitor.databaseCount());
		SetFailure(failure, CoreError::KeyUnavailable, text);
		return;
	}
	if (!monitor.dataPath().isEmpty())
	{
		const QString text = QStringLiteral("No database key was captured. Restart WeChat and sign in while the capture is running.");
		SetFailure(failure, CoreError::KeyUnavailable, text);
		return;
	}
	const QString text = QStringLiteral("The WeChat data directory was not found. Sign in to WeChat and try again.");
	SetFailure(failure, CoreError::KeyUnavailable, text);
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
	const std::optional<CaptureTarget> target = ResolveTarget(request.environment.versionText);
	if (!target)
	{
		const QString versionText = request.environment.versionText.isEmpty() ? QStringLiteral("unknown") : request.environment.versionText;
		SetFailure(failure, CoreError::UnsupportedVersion,
		           QStringLiteral("No AES offset for WeChat %1. Add this exact version to offsetv4.json.").arg(versionText));
		return std::nullopt;
	}
	LocalIpcSecurity security;
	if (!security.valid())
	{
		SetFailure(failure, CoreError::HookUnavailable, QStringLiteral("Failed to build the local security descriptor"));
		return std::nullopt;
	}
	JCaptureMonitor monitor(JCaptureSettings::load(), request.environment.dataPath, request.idleTimeoutMs);
	QString message;
	if (!monitor.openJournal(security.attributes(), &message))
	{
		SetFailure(failure, CoreError::HookUnavailable, message);
		return std::nullopt;
	}
	const QString modulePath = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("wechathook.dll"));
	JHookSession session(request.environment.pid, modulePath);
	if (!session.connect(security.attributes(), gs_connectTimeoutMs, &message))
	{
		SetFailure(failure, CoreError::HookUnavailable, message);
		return std::nullopt;
	}
	if (!session.start(target->aesRva, target->prologue, monitor.journalName(), monitor.eventName(), &message))
	{
		SetFailure(failure, CoreError::HookUnavailable, message);
		return std::nullopt;
	}
	HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, request.environment.pid);
	CoreError code = CoreError::UnknownError;
	QString captureError;
	const bool complete = monitor.run(process, callbacks.cancelled, callbacks.progress, code, captureError);
	session.stop();
	if (process != nullptr)
		CloseHandle(process);
	if (!complete)
	{
		DescribeCaptureFailure(monitor, code, captureError, failure);
		if (!ShouldReturnPartial(code, monitor.matchedCount()))
			return std::nullopt;
		return JHookCapture::buildResult(monitor, false, failure.message);
	}
	return JHookCapture::buildResult(monitor, true, QString());
}

JHookCaptureResult JHookCapture::buildResult(JCaptureMonitor &monitor, bool complete, const QString &message)
{
	JHookCaptureResult result;
	result.dataPath = monitor.dataPath();
	result.keys = monitor.takeKeys();
	result.complete = complete;
	result.message = message;
	const qint64 dropped = static_cast<qint64>(monitor.droppedCount());
	if (dropped > 0)
	{
		const QString warning = QStringLiteral("%1 captured keys were dropped").arg(dropped);
		result.message = result.message.isEmpty() ? warning : result.message + QStringLiteral("; ") + warning;
	}
	return result;
}
