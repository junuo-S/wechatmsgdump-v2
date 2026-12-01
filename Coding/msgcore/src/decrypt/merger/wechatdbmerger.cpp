#include "decrypt/merger/wechatdbmerger.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QVariant>

#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.merger");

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

static bool ListTables(QSqlDatabase &database, QStringList &tables)
{
	QSqlQuery query(database);
	if (!query.exec(QStringLiteral("SELECT name FROM src.sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'")))
		return false;
	while (query.next())
		tables.append(query.value(0).toString());
	return true;
}

static bool FindTableName(QSqlDatabase &database, const QString &table, QString *existing)
{
	existing->clear();
	QSqlQuery query(database);
	query.prepare(QStringLiteral("SELECT name FROM main.sqlite_master WHERE type='table' AND lower(name) = lower(?)"));
	query.addBindValue(table);
	if (!query.exec())
		return false;
	if (query.next())
		*existing = query.value(0).toString();
	return true;
}

static bool EnsureSenderTable(QSqlDatabase &database)
{
	QSqlQuery create(database);
	return create.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS main.wmd_sender (table_name TEXT NOT NULL, local_id INTEGER NOT NULL, user_name TEXT)"));
}

static bool EmbedSenderNames(QSqlDatabase &database, const QStringList &tables)
{
	const QStringList nameColumns = ListColumns(database, QStringLiteral("src"), QStringLiteral("Name2Id"));
	if (nameColumns.isEmpty() || !nameColumns.contains(QStringLiteral("user_name")))
		return true;
	QString existing;
	if (!FindTableName(database, QStringLiteral("wmd_sender"), &existing) || !EnsureSenderTable(database))
		return false;
	for (const QString &table : tables)
	{
		if (!table.startsWith(QStringLiteral("Msg_")))
			continue;
		const QStringList messageColumns = ListColumns(database, QStringLiteral("main"), table);
		if (!messageColumns.contains(QStringLiteral("real_sender_id")))
			continue;
		QSqlQuery insert(database);
		const QString sql = QStringLiteral("INSERT INTO main.wmd_sender (table_name, local_id, user_name) "
			"SELECT %1, m.real_sender_id, n.user_name FROM src.%2 AS m JOIN src.Name2Id AS n ON n.rowid = m.real_sender_id "
			"GROUP BY m.real_sender_id").arg(QuoteLiteral(table), QuoteIdentifier(table));
		if (!insert.exec(sql))
			return false;
	}
	return true;
}

static bool CreateTable(QSqlDatabase &database, const QString &table)
{
	QSqlQuery info(database);
	if (!info.exec(QStringLiteral("PRAGMA %1.table_info(%2)").arg(QuoteIdentifier(QStringLiteral("src")), QuoteIdentifier(table))))
		return false;
	QStringList definitions;
	while (info.next())
	{
		QString definition = QuoteIdentifier(info.value(1).toString());
		const QString type = info.value(2).toString();
		if (!type.isEmpty())
			definition += QLatin1Char(' ') + type;
		const QVariant defaultValue = info.value(4);
		if (!defaultValue.isNull())
			definition += QStringLiteral(" DEFAULT ") + defaultValue.toString();
		definitions.append(definition);
	}
	if (definitions.isEmpty())
		return false;
	QSqlQuery create(database);
	return create.exec(QStringLiteral("CREATE TABLE main.%1 (%2)").arg(QuoteIdentifier(table), definitions.join(QStringLiteral(", "))));
}

static bool MergeTable(QSqlDatabase &database, const QString &table, bool *merged)
{
	*merged = false;
	QString existing;
	if (!FindTableName(database, table, &existing))
		return false;
	if (!existing.isEmpty() && existing != table)
		return true;
	if (existing.isEmpty() && !CreateTable(database, table))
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
	if (!insert.exec(QStringLiteral("INSERT INTO main.%1 (%2) SELECT %2 FROM src.%1").arg(QuoteIdentifier(table), columnList)))
		return false;
	*merged = true;
	return true;
}

static bool BeginTransaction(QSqlDatabase &database)
{
	QSqlQuery begin(database);
	return begin.exec(QStringLiteral("BEGIN IMMEDIATE"));
}

static bool EndTransaction(QSqlDatabase &database, bool commit)
{
	QSqlQuery end(database);
	return end.exec(commit ? QStringLiteral("COMMIT") : QStringLiteral("ROLLBACK"));
}

static bool MergeOneDatabase(QSqlDatabase &database, const QString &databasePath, bool *merged, int *failedTables)
{
	*merged = false;
	QSqlQuery attach(database);
	if (!attach.exec(QStringLiteral("ATTACH DATABASE %1 AS src").arg(QuoteLiteral(databasePath))))
		return false;
	bool succeeded = BeginTransaction(database);
	QStringList tables;
	if (succeeded && !ListTables(database, tables))
		succeeded = false;
	for (qsizetype index = 0; succeeded && index < tables.size(); ++index)
	{
		bool tableMerged = false;
		if (!MergeTable(database, tables.at(index), &tableMerged))
			++*failedTables;
		else if (tableMerged)
			*merged = true;
	}
	if (succeeded && !EmbedSenderNames(database, tables))
	{
		QSqlQuery drop(database);
		drop.exec(QStringLiteral("DROP TABLE IF EXISTS main.wmd_sender"));
	}
	if (!EndTransaction(database, succeeded))
		succeeded = false;
	QSqlQuery detach(database);
	if (!detach.exec(QStringLiteral("DETACH DATABASE src")))
		succeeded = false;
	return succeeded;
}

JMergeReport JWeChatDBMerger::merge(const QStringList &databasePaths, const QString &outputPath, const std::function<void(int, int)> &progress)
{
	JMergeReport report;
	JUNUOLOG_INFO("merging {} databases into '{}'", static_cast<int>(databasePaths.size()), outputPath.toStdString());
	QDir().mkpath(QFileInfo(outputPath).absolutePath());
	if (!QFile::remove(outputPath) && QFile::exists(outputPath))
	{
		JUNUOLOG_ERROR("the existing merge output '{}' could not be removed", outputPath.toStdString());
		return report;
	}
	const QString connectionName = QStringLiteral("wmd_merge_%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()));
	{
		QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
		database.setDatabaseName(outputPath);
		report.created = database.open();
		if (!report.created)
		{
			JUNUOLOG_ERROR("the merge database '{}' could not be opened: {}", outputPath.toStdString(), database.lastError().text().toStdString());
			database.close();
		}
		else
		{
			for (qsizetype index = 0; index < databasePaths.size(); ++index)
			{
				bool merged = false;
				const QString sourcePath = databasePaths.at(index);
				if (MergeOneDatabase(database, sourcePath, &merged, &report.failedTables))
				{
					if (merged)
					{
						++report.mergedDatabases;
						JUNUOLOG_DEBUG("merged '{}': {}/{}", QFileInfo(sourcePath).fileName().toStdString(), static_cast<int>(index + 1),
						               static_cast<int>(databasePaths.size()));
					}
					else
						JUNUOLOG_DEBUG("'{}' had no tables that could be merged", QFileInfo(sourcePath).fileName().toStdString());
				}
				else
					JUNUOLOG_WARN("failed to merge '{}'", QFileInfo(sourcePath).fileName().toStdString());
				if (progress)
					progress(static_cast<int>(index + 1), static_cast<int>(databasePaths.size()));
			}
			JUNUOLOG_INFO("merge report: created={}, mergedDatabases={}, failedTables={}", report.created, report.mergedDatabases, report.failedTables);
			database.close();
		}
	}
	QSqlDatabase::removeDatabase(connectionName);
	return report;
}
