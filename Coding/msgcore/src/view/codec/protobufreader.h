#pragma once

#include <QByteArray>
#include <QHash>
#include <QVector>

struct JProtoField
{
	int field = 0;
	int wire = 0;
	quint64 varint = 0;
	QByteArray bytes;
};

class JProtobufReader
{
public:
	static QVector<JProtoField> scan(const QByteArray &data);
};

class JBytesExtra
{
public:
	void parse(const QByteArray &data);
	QString value(int field) const;
	quint64 varint(int field) const;
	bool isEmpty() const;

private:
	QHash<int, QString> m_values;
	QHash<int, quint64> m_varints;
};
