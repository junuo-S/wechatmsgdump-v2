#pragma once

#include <QString>

class JAppMessageXml
{
public:
	static QString field(const QString &xml, const QString &name);
	static QString rawField(const QString &xml, const QString &name);
	static QString attribute(const QString &xml, const QString &tagName, const QString &attributeName);
	static QString plainText(const QString &xml);
	static QString unwrap(const QString &value);
	static QString decodeEntities(const QString &value);
};
