#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

#include <optional>

#include "core_types.h"
#include "decrypt/hook/hookcapturetypes.h"
#include "decrypt/hook/hooktarget.h"
#include "decrypt/processreader/iwechatprocessreader.h"

struct JHookCaptureRequest
{
	WeChatProcessInfo environment;
	JHookTarget target;
	int idleTimeoutMs = 60000;
};

struct JHookCaptureResult
{
	QHash<QString, QByteArray> keys;
	QString dataPath;
};

class JHookCapture
{
public:
	std::optional<JHookCaptureResult> run(const JHookCaptureRequest &request, const JHookCaptureCallbacks &callbacks, JHookCaptureError *error) const;
};
