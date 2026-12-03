#pragma once

#include <QByteArray>
#include <QString>

class QFile;

namespace wechat4wal
{
bool Merge(QFile &database, const QString &walPath, const QByteArray &key, QString *errorMessage);
}
