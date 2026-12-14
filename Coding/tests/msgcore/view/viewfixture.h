#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace JViewFixture
{
QString CreateV39Database(const QString &directory);
QString CreateV4Database(const QString &directory);
QByteArray Lz4Compress(const QByteArray &input);
QByteArray ZstdCompress(const QByteArray &input);
QByteArray BytesExtraSender(const QString &userName);
QByteArray RoomRosterBuffer(const QList<QPair<QString, QString>> &members);
QString SelfUserName();
QString GroupTalker();
QString BlankSlotTalker();
}
