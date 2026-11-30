#include "view/codec/protobufreader.h"

static bool ReadVarint(const QByteArray &data, int *offset, quint64 *value)
{
	if (offset == nullptr || value == nullptr)
		return false;
	int position = *offset;
	quint64 result = 0;
	int shift = 0;
	while (position < data.size() && shift < 64)
	{
		const unsigned char byte = static_cast<unsigned char>(data.at(position));
		result |= static_cast<quint64>(byte & 0x7F) << shift;
		++position;
		if ((byte & 0x80) == 0)
		{
			*offset = position;
			*value = result;
			return true;
		}
		shift += 7;
	}
	return false;
}

QVector<JProtoField> JProtobufReader::scan(const QByteArray &data)
{
	QVector<JProtoField> fields;
	int offset = 0;
	while (offset < data.size())
	{
		quint64 key = 0;
		if (!ReadVarint(data, &offset, &key))
			break;
		const int fieldNumber = static_cast<int>(key >> 3);
		const int wireType = static_cast<int>(key & 0x07);
		if (fieldNumber <= 0)
			break;
		JProtoField field;
		field.field = fieldNumber;
		field.wire = wireType;
		if (wireType == 0)
		{
			if (!ReadVarint(data, &offset, &field.varint))
				break;
			fields.push_back(field);
		}
		else if (wireType == 1)
		{
			if (offset + 8 > data.size())
				break;
			field.bytes = data.mid(offset, 8);
			offset += 8;
			fields.push_back(field);
		}
		else if (wireType == 2)
		{
			quint64 length = 0;
			if (!ReadVarint(data, &offset, &length))
				break;
			if (length > static_cast<quint64>(data.size() - offset))
				break;
			field.bytes = data.mid(offset, static_cast<int>(length));
			offset += static_cast<int>(length);
			fields.push_back(field);
		}
		else if (wireType == 5)
		{
			if (offset + 4 > data.size())
				break;
			field.bytes = data.mid(offset, 4);
			offset += 4;
			fields.push_back(field);
		}
		else
		{
			break;
		}
	}
	return fields;
}

void JBytesExtra::parse(const QByteArray &data)
{
	m_values.clear();
	m_varints.clear();
	const QVector<JProtoField> fields = JProtobufReader::scan(data);
	for (const JProtoField &field : fields)
	{
		if (field.wire == 2)
			m_values.insert(field.field, QString::fromUtf8(field.bytes));
		else if (field.wire == 0)
			m_varints.insert(field.field, field.varint);
	}
}

QString JBytesExtra::value(int field) const
{
	return m_values.value(field);
}

quint64 JBytesExtra::varint(int field) const
{
	return m_varints.value(field);
}

bool JBytesExtra::isEmpty() const
{
	return m_values.isEmpty() && m_varints.isEmpty();
}
