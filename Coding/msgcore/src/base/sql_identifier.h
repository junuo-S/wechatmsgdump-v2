#pragma once

#include <QString>

inline QString QuoteIdentifier(const QString &identifier)
{
	QString quoted = identifier;
	quoted.replace(QLatin1Char('"'), QStringLiteral("\"\""));
	return QLatin1Char('"') + quoted + QLatin1Char('"');
}

inline QString QuoteLiteral(const QString &text)
{
	QString escaped = text;
	escaped.replace(QLatin1Char('\''), QStringLiteral("''"));
	return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}
