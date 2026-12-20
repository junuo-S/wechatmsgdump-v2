#pragma once

#include <QSet>
#include <QString>

#include <cstdint>

#include "core_types.h"

class JSqliteConnection;

struct JAnalyticsSource
{
	QString table;
	bool filterByTalker = false;
};

enum class JAnalyticsSelfSource : std::uint16_t
{
	None = 0,
	Name2Id,
	SenderTable
};

struct JAnalyticsSchema
{
	WeChatVersion version = WeChatVersion::UnknownVersion;
	bool valid = false;
	bool singleTable = false;
	bool sentAvailable = false;
	JAnalyticsSelfSource selfSource = JAnalyticsSelfSource::None;
	QString timeColumn;
	QString talkerColumn;
	QString typeExpression;
	QString selfColumn;
	QString textColumn;
	QString compressedColumn;
	QString compressionTypeColumn;

	static JAnalyticsSchema probe(const JSqliteConnection &connection, WeChatVersion version, QString *errorMessage);

	QSet<std::int64_t> selfIdsFor(const JSqliteConnection &connection, const QString &table, const QString &talker,
		const QString &selfUserName) const;

	static bool senderMapAvailable(const JSqliteConnection &connection, const QString &table);

	QString selfExpression(const QSet<std::int64_t> &selfIds) const;
	QString selfExpressionFor(const JSqliteConnection &connection, const QString &table, const QString &talker,
		const QString &selfUserName, bool *selfKnown) const;

	QString textExpression() const;
};
