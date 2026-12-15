#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

struct JChatRoomRosterEntry
{
	QString userName;
	QString nickName;
};

QList<JChatRoomRosterEntry> JParseChatRoomRoster(const QByteArray &buffer);
