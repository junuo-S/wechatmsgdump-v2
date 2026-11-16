#pragma once

#include <QString>

#include <functional>

#include "core_types.h"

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
