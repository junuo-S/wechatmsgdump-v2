#pragma once

#include <QByteArray>
#include <QString>

class JLz4BlockDecoder
{
public:
	static bool decode(const QByteArray &data, QByteArray *output, QString *errorMessage);
};
