#pragma once

#include <QString>

struct JCaptureConfig
{
	int minMatched = 37;
	int settleMs = 3000;
	static JCaptureConfig load(const QString &path = QStringLiteral(":/configs/capture.json"));
};
