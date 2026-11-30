#pragma once

#include <QByteArray>
#include <QString>
#include <QVariant>

class JPayloadDecoder
{
public:
	static QString decodeV3(const QString &content, const QByteArray &compressed, QString *errorMessage);
	static QString decodeV4(const QVariant &content, const QVariant &compressed, int compressionType, QString *errorMessage);
};
