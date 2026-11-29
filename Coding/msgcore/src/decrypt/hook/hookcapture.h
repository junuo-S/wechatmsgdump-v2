#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

#include <functional>
#include <optional>

#include "core_types.h"
#include "decrypt/hook/capturemonitor.h"
#include "decrypt/processreader/iwechatprocessreader.h"

struct JHookCaptureRequest
{
	WeChatProcessInfo environment;
	int idleTimeoutMs = 60000;
};

struct JHookCaptureResult
{
	QHash<QString, QByteArray> keys;
	QString dataPath;
	bool complete = true;
	QString message;
};

struct JHookCaptureCallbacks
{
	std::function<bool()> cancelled;
	std::function<void(int matched, int total)> progress;
};

struct JHookCaptureError
{
	CoreError code = CoreError::UnknownError;
	QString message;
};

inline bool ShouldReturnPartial(CoreError code, int matchedCount)
{
	return code != CoreError::Cancelled && matchedCount > 0;
}

class JHookCapture
{
public:
	std::optional<JHookCaptureResult> run(const JHookCaptureRequest &request, const JHookCaptureCallbacks &callbacks, JHookCaptureError *error) const;
	static JHookCaptureResult buildResult(JCaptureMonitor &monitor, bool complete, const QString &message);
};
