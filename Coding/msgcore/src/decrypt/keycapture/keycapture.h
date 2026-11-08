#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

class JWeChatKeyCapture
{
public:
	static QList<QByteArray> capture(quint32 processId, const QString &hookPath, int timeoutMs);
};
