#pragma once

#include <QByteArray>
#include <QString>

class JZstdDecoder
{
public:
	static bool isZstdFrame(const QByteArray &data);
	static bool decode(const QByteArray &data, QByteArray *output, QString *errorMessage);
};
