#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

#include <functional>
#include <optional>

#include "core_types.h"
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

class JHookCapture
{
public:
	std::optional<JHookCaptureResult> run(const JHookCaptureRequest &request, const JHookCaptureCallbacks &callbacks, JHookCaptureError *error) const;
};
