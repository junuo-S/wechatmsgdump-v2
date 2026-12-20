#include "view/codec/appmessagexml.h"

#include <QRegularExpression>
#include <QStringList>

static bool LocateTag(const QString &xml, const QString &name, int from, int *attributesStart, int *attributesEnd,
	int *innerStart, int *innerEnd, bool *selfClosing)
{
	if (attributesStart == nullptr || attributesEnd == nullptr || innerStart == nullptr || innerEnd == nullptr || selfClosing == nullptr)
		return false;
	const QString openToken = QStringLiteral("<") + name;
	int position = xml.indexOf(openToken, from);
	while (position >= 0)
	{
		const int after = position + openToken.size();
		if (after >= xml.size())
			return false;
		const QChar next = xml.at(after);
		if (!next.isSpace() && next != QLatin1Char('>') && next != QLatin1Char('/'))
		{
			position = xml.indexOf(openToken, position + 1);
			continue;
		}
		const int close = xml.indexOf(QLatin1Char('>'), after);
		if (close < 0)
			return false;
		const bool self = close > after && xml.at(close - 1) == QLatin1Char('/');
		*attributesStart = after;
		*attributesEnd = self ? close - 1 : close;
		*selfClosing = self;
		if (self)
		{
			*innerStart = close + 1;
			*innerEnd = close + 1;
			return true;
		}
		const QString closeToken = QStringLiteral("</") + name + QStringLiteral(">");
		const int innerClose = xml.indexOf(closeToken, close + 1);
		if (innerClose < 0)
			return false;
		*innerStart = close + 1;
		*innerEnd = innerClose;
		return true;
	}
	return false;
}

QString JAppMessageXml::field(const QString &xml, const QString &name)
{
	int attributesStart = 0;
	int attributesEnd = 0;
	int innerStart = 0;
	int innerEnd = 0;
	bool selfClosing = false;
	if (!LocateTag(xml, name, 0, &attributesStart, &attributesEnd, &innerStart, &innerEnd, &selfClosing))
		return QString();
	const QString raw = xml.mid(innerStart, innerEnd - innerStart);
	const QString trimmed = raw.trimmed();
	if (trimmed.startsWith(QStringLiteral("<![CDATA[")) && trimmed.endsWith(QStringLiteral("]]>")))
		return unwrap(raw).trimmed();
	return decodeEntities(unwrap(raw)).trimmed();
}

QString JAppMessageXml::rawField(const QString &xml, const QString &name)
{
	int attributesStart = 0;
	int attributesEnd = 0;
	int innerStart = 0;
	int innerEnd = 0;
	bool selfClosing = false;
	if (!LocateTag(xml, name, 0, &attributesStart, &attributesEnd, &innerStart, &innerEnd, &selfClosing))
		return QString();
	return unwrap(xml.mid(innerStart, innerEnd - innerStart)).trimmed();
}

QString JAppMessageXml::attribute(const QString &xml, const QString &tagName, const QString &attributeName)
{
	int attributesStart = 0;
	int attributesEnd = 0;
	int innerStart = 0;
	int innerEnd = 0;
	bool selfClosing = false;
	if (!LocateTag(xml, tagName, 0, &attributesStart, &attributesEnd, &innerStart, &innerEnd, &selfClosing))
		return QString();
	const QString attributes = xml.mid(attributesStart, attributesEnd - attributesStart);
	int position = 0;
	while (position < attributes.size())
	{
		while (position < attributes.size() && attributes.at(position).isSpace())
			++position;
		const int nameStart = position;
		while (position < attributes.size() && !attributes.at(position).isSpace() && attributes.at(position) != QLatin1Char('='))
			++position;
		const QString name = attributes.mid(nameStart, position - nameStart);
		while (position < attributes.size() && attributes.at(position).isSpace())
			++position;
		if (position >= attributes.size() || attributes.at(position) != QLatin1Char('='))
			continue;
		++position;
		while (position < attributes.size() && attributes.at(position).isSpace())
			++position;
		if (position >= attributes.size())
			break;
		const QChar quote = attributes.at(position);
		QString value;
		if (quote == QLatin1Char('"') || quote == QLatin1Char('\''))
		{
			++position;
			const int valueStart = position;
			while (position < attributes.size() && attributes.at(position) != quote)
				++position;
			value = attributes.mid(valueStart, position - valueStart);
			++position;
		}
		else
		{
			const int valueStart = position;
			while (position < attributes.size() && !attributes.at(position).isSpace())
				++position;
			value = attributes.mid(valueStart, position - valueStart);
		}
		if (name == attributeName)
			return decodeEntities(value);
	}
	return QString();
}

QString JAppMessageXml::plainText(const QString &xml)
{
	if (!xml.contains(QLatin1Char('<')))
		return xml;
	const QString title = field(xml, QStringLiteral("title"));
	if (!title.isEmpty())
		return title;
	return QString();
}

QString JAppMessageXml::unwrap(const QString &value)
{
	const QString trimmed = value.trimmed();
	if (trimmed.startsWith(QStringLiteral("<![CDATA[")) && trimmed.endsWith(QStringLiteral("]]>")))
		return trimmed.mid(9, trimmed.size() - 12);
	return value;
}

QString JAppMessageXml::decodeEntities(const QString &value)
{
	if (!value.contains(QLatin1Char('&')))
		return value;
	QString output;
	output.reserve(value.size());
	qsizetype position = 0;
	while (position < value.size())
	{
		const qsizetype ampersand = value.indexOf(QLatin1Char('&'), position);
		if (ampersand < 0)
		{
			output += value.mid(position);
			break;
		}
		output += value.mid(position, ampersand - position);
		const qsizetype semicolon = value.indexOf(QLatin1Char(';'), ampersand + 1);
		if (semicolon < 0 || semicolon - ampersand > 16)
		{
			output += QLatin1Char('&');
			position = ampersand + 1;
			continue;
		}
		const QString token = value.mid(ampersand + 1, semicolon - ampersand - 1);
		QString decoded;
		bool recognized = true;
		if (token == QLatin1String("lt"))
			decoded = QStringLiteral("<");
		else if (token == QLatin1String("gt"))
			decoded = QStringLiteral(">");
		else if (token == QLatin1String("quot"))
			decoded = QStringLiteral("\"");
		else if (token == QLatin1String("apos"))
			decoded = QStringLiteral("'");
		else if (token == QLatin1String("amp"))
			decoded = QStringLiteral("&");
		else if (token.startsWith(QLatin1Char('#')))
		{
			const bool hexadecimal = token.size() > 2 && (token.at(1) == QLatin1Char('x') || token.at(1) == QLatin1Char('X'));
			const QString digits = token.mid(hexadecimal ? 2 : 1);
			bool ok = false;
			const char32_t code = static_cast<char32_t>(digits.toUInt(&ok, hexadecimal ? 16 : 10));
			recognized = ok && code > 0 && code <= 0x10FFFF && !(code >= 0xD800 && code <= 0xDFFF);
			if (recognized)
				decoded = QString::fromUcs4(&code, 1);
		}
		else
			recognized = false;
		if (recognized)
		{
			output += decoded;
			position = semicolon + 1;
		}
		else
		{
			output += value.mid(ampersand, semicolon - ampersand + 1);
			position = semicolon + 1;
		}
	}
	return output;
}
