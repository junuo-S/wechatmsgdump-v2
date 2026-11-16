#include "decrypt/hook/captureconfig.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QtGlobal>

JCaptureConfig JCaptureConfig::load(const QString &path)
{
	JCaptureConfig config;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return config;
	const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
	const QJsonValue minMatched = root.value(QStringLiteral("minMatched"));
	if (minMatched.isDouble())
		config.minMatched = qBound(1, minMatched.toInt(config.minMatched), 10000);
	const QJsonValue settleMs = root.value(QStringLiteral("settleMs"));
	if (settleMs.isDouble())
		config.settleMs = qBound(0, settleMs.toInt(config.settleMs), 60000);
	return config;
}
