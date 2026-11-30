#pragma once

#include <QByteArray>
#include <QString>

namespace JViewFixture
{
QString CreateV39Database(const QString &directory);
QString CreateV4Database(const QString &directory);
QByteArray Lz4Compress(const QByteArray &input);
QByteArray ZstdCompress(const QByteArray &input);
QByteArray BytesExtraSender(const QString &userName);
QString SelfUserName();
QString GroupTalker();
}
