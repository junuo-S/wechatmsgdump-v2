#include "decrypt/merger/wechatdbmerger.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QThread>
#include <QVariant>

static QString QuoteIdentifier(const QString &name)
{
	QString escaped = name;
	escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
	return QLatin1Char('"') + escaped + QLatin1Char('"');
}

static QString QuoteLiteral(const QString &text)
{
	QString escaped = text;
	escaped.replace(QLatin1Char('\''), QStringLiteral("''"));
	return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

static QStringList ListColumns(QSqlDatabase &database, const QString &schema, const QString &table)
{
	QStringList columns;
	QSqlQuery query(database);
	if (!query.exec(QStringLiteral("PRAGMA %1.table_info(%2)").arg(QuoteIdentifier(schema), QuoteIdentifier(table))))
		return columns;
	while (query.next())
		columns.append(query.value(1).toString());
	return columns;
}

static QStringList ListTables(QSqlDatabase &database)
{
	QStringList tables;
	QSqlQuery query(database);
	if (!query.exec(QStringLiteral("SELECT name FROM src.sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'")))
		return tables;
	while (query.next())
		tables.append(query.value(0).toString());
	return tables;
}

static bool TableExists(QSqlDatabase &database, const QString &table)
{
	QSqlQuery query(database);
	query.prepare(QStringLiteral("SELECT 1 FROM main.sqlite_master WHERE type='table' AND name = ?"));
	query.addBindValue(table);
	return query.exec() && query.next();
}

static bool CreateTable(QSqlDatabase &database, const QString &table)
{
	QSqlQuery definitionQuery(database);
	definitionQuery.prepare(QStringLiteral("SELECT sql FROM src.sqlite_master WHERE type='table' AND name = ?"));
	definitionQuery.addBindValue(table);
	if (!definitionQuery.exec() || !definitionQuery.next())
		return false;
	const QString definition = definitionQuery.value(0).toString();
	if (definition.isEmpty())
		return false;
	QSqlQuery create(database);
	return create.exec(definition);
}

static bool MergeTable(QSqlDatabase &database, const QString &table)
{
	if (!TableExists(database, table) && !CreateTable(database, table))
		return false;
	const QStringList mainColumns = ListColumns(database, QStringLiteral("main"), table);
	const QStringList sourceColumns = ListColumns(database, QStringLiteral("src"), table);
	QStringList commonColumns;
	for (const QString &column : mainColumns)
	{
		if (sourceColumns.contains(column))
			commonColumns.append(QuoteIdentifier(column));
	}
	if (commonColumns.isEmpty())
		return true;
	const QString columnList = commonColumns.join(QStringLiteral(", "));
	QSqlQuery insert(database);
	return insert.exec(QStringLiteral("INSERT OR IGNORE INTO main.%1 (%2) SELECT %2 FROM src.%1").arg(QuoteIdentifier(table), columnList));
}

static bool MergeOneDatabase(QSqlDatabase &database, const QString &databasePath)
{
	QSqlQuery attach(database);
	if (!attach.exec(QStringLiteral("ATTACH DATABASE %1 AS src").arg(QuoteLiteral(databasePath))))
		return false;
	bool merged = false;
	for (const QString &table : ListTables(database))
	{
		if (MergeTable(database, table))
			merged = true;
	}
	QSqlQuery detach(database);
	detach.exec(QStringLiteral("DETACH DATABASE src"));
	return merged;
}

JMergeReport JWeChatDBMerger::merge(const QStringList &databasePaths, const QString &outputPath, const std::function<void(int, int)> &progress)
{
	JMergeReport report;
	QDir().mkpath(QFileInfo(outputPath).absolutePath());
	QFile::remove(outputPath);
	const QString connectionName = QStringLiteral("wmd_merge_%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()));
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(outputPath);
		report.created = database.open();
		if (report.created)
		{
			for (qsizetype index = 0; index < databasePaths.size(); ++index)
			{
				if (MergeOneDatabase(database, databasePaths.at(index)))
					++report.mergedDatabases;
				if (progress)
					progress(static_cast<int>(index + 1), static_cast<int>(databasePaths.size()));
			}
			database.close();
		}
	}
	QSqlDatabase::removeDatabase(connectionName);
	return report;
}
