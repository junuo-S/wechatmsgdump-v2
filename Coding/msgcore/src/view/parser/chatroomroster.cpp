#include "view/parser/chatroomroster.h"

namespace
{
constexpr quint32 FieldMask = 0x7;
constexpr int MaxVarintShift = 63;

bool ReadVarint(const QByteArray &buffer, qsizetype *offset, quint64 *value)
{
	quint64 result = 0;
	int shift = 0;
	while (*offset < buffer.size())
	{
		const quint8 byte = static_cast<quint8>(buffer.at(*offset));
		++(*offset);
		result |= static_cast<quint64>(byte & 0x7F) << shift;
		if ((byte & 0x80) == 0)
		{
			*value = result;
			return true;
		}
		shift += 7;
		if (shift > MaxVarintShift)
			return false;
	}
	return false;
}

bool ReadDelimited(const QByteArray &buffer, qsizetype *offset, QByteArray *payload)
{
	quint64 length = 0;
	if (!ReadVarint(buffer, offset, &length))
		return false;
	if (length > static_cast<quint64>(buffer.size() - *offset))
		return false;
	*payload = buffer.mid(*offset, static_cast<qsizetype>(length));
	*offset += static_cast<qsizetype>(length);
	return true;
}

bool SkipField(const QByteArray &buffer, qsizetype *offset, quint32 wireType)
{
	switch (wireType)
	{
	case 0:
	{
		quint64 ignored = 0;
		return ReadVarint(buffer, offset, &ignored);
	}
	case 1:
		if (buffer.size() - *offset < 8)
			return false;
		*offset += 8;
		return true;
	case 5:
		if (buffer.size() - *offset < 4)
			return false;
		*offset += 4;
		return true;
	default:
		return false;
	}
}

QString EntryText(const QByteArray &payload)
{
	return QString::fromUtf8(payload).remove(QChar(u'\0'));
}

JChatRoomRosterEntry ParseMember(const QByteArray &payload, bool *hasUserName)
{
	JChatRoomRosterEntry entry;
	*hasUserName = false;
	qsizetype offset = 0;
	while (offset < payload.size())
	{
		quint64 key = 0;
		if (!ReadVarint(payload, &offset, &key))
			break;
		const quint32 field = static_cast<quint32>(key >> 3);
		const quint32 wireType = static_cast<quint32>(key & FieldMask);
		if (wireType != 2)
		{
			if (!SkipField(payload, &offset, wireType))
				break;
			continue;
		}
		QByteArray value;
		if (!ReadDelimited(payload, &offset, &value))
			break;
		if (field == 1 && !*hasUserName)
		{
			entry.userName = EntryText(value);
			*hasUserName = !entry.userName.isEmpty();
		}
		else if (field == 2 && entry.nickName.isEmpty())
		{
			entry.nickName = EntryText(value);
		}
	}
	return entry;
}
}

QList<JChatRoomRosterEntry> JParseChatRoomRoster(const QByteArray &buffer)
{
	QList<JChatRoomRosterEntry> entries;
	qsizetype offset = 0;
	while (offset < buffer.size())
	{
		quint64 key = 0;
		if (!ReadVarint(buffer, &offset, &key))
			break;
		const quint32 field = static_cast<quint32>(key >> 3);
		const quint32 wireType = static_cast<quint32>(key & FieldMask);
		if (wireType != 2)
		{
			if (!SkipField(buffer, &offset, wireType))
				break;
			continue;
		}
		QByteArray payload;
		if (!ReadDelimited(buffer, &offset, &payload))
			break;
		if (field != 1)
			continue;
		bool hasUserName = false;
		const JChatRoomRosterEntry entry = ParseMember(payload, &hasUserName);
		if (hasUserName)
			entries.append(entry);
	}
	return entries;
}
