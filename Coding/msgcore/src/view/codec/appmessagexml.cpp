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
	return decodeEntities(unwrap(xml.mid(innerStart, innerEnd - innerStart))).trimmed();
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
	QString result = value;
	result.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
	result.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
	result.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
	result.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
	result.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
	static const QRegularExpression numeric(QStringLiteral("&#(x?)([0-9A-Fa-f]+);"));
	QString output;
	int offset = 0;
	QRegularExpressionMatchIterator matches = numeric.globalMatch(result);
	while (matches.hasNext())
	{
		const QRegularExpressionMatch match = matches.next();
		output += result.mid(offset, match.capturedStart() - offset);
		bool ok = false;
		const char32_t code = static_cast<char32_t>(match.captured(2).toUInt(&ok, match.captured(1).isEmpty() ? 10 : 16));
		if (ok && code > 0 && code <= 0x10FFFF)
			output += QString::fromUcs4(&code, 1);
		offset = match.capturedEnd();
	}
	output += result.mid(offset);
	return output;
}
