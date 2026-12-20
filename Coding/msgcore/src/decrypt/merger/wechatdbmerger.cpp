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

#include "base/sql_identifier.h"

JUNUOLOG_MODULE("core.merger");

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

static bool HasSourceTable(QSqlDatabase &database, const QString &table)
{
	QSqlQuery query(database);
	query.prepare(QStringLiteral("SELECT name FROM src.sqlite_master WHERE type='table' AND lower(name) = lower(?)"));
	query.addBindValue(table);
	if (!query.exec())
		return false;
	return query.next();
}

static bool IsExternalIdIndex(QSqlDatabase &database, const QString &table)
{
	if (table.compare(QStringLiteral("name2id"), Qt::CaseInsensitive) != 0)
		return false;
	return !HasSourceTable(database, QStringLiteral("contact"));
}

static bool EnsureSenderTable(QSqlDatabase &database)
{
	QSqlQuery create(database);
	return create.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS main.wmd_sender (table_name TEXT NOT NULL, local_id INTEGER NOT NULL, user_name TEXT)"));
}

static bool EmbedSenderNames(QSqlDatabase &database, const QStringList &tables)
{
	const QStringList nameColumns = ListColumns(database, QStringLiteral("src"), QStringLiteral("Name2Id"));
	if (nameColumns.isEmpty())
		return true;
	QString nameColumn;
	if (nameColumns.contains(QStringLiteral("user_name")))
		nameColumn = QStringLiteral("user_name");
	else if (nameColumns.contains(QStringLiteral("username")))
		nameColumn = QStringLiteral("username");
	else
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
			"SELECT %1, m.real_sender_id, n.%3 FROM src.%2 AS m JOIN src.Name2Id AS n ON n.rowid = m.real_sender_id "
			"GROUP BY m.real_sender_id").arg(QuoteLiteral(table), QuoteIdentifier(table), QuoteIdentifier(nameColumn));
		if (!insert.exec(sql))
			return false;
	}
	return true;
}

static bool EnsureMemberTable(QSqlDatabase &database)
{
	QSqlQuery create(database);
	return create.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS main.wmd_member (room_name TEXT NOT NULL, member_name TEXT NOT NULL)"));
}

static bool EmbedGroupMembers(QSqlDatabase &database)
{
	if (!HasSourceTable(database, QStringLiteral("chat_room")) || !HasSourceTable(database, QStringLiteral("chatroom_member")) ||
		!HasSourceTable(database, QStringLiteral("name2id")))
		return true;
	const QStringList idColumns = ListColumns(database, QStringLiteral("src"), QStringLiteral("name2id"));
	QString idColumn;
	if (idColumns.contains(QStringLiteral("user_name")))
		idColumn = QStringLiteral("user_name");
	else if (idColumns.contains(QStringLiteral("username")))
		idColumn = QStringLiteral("username");
	if (idColumn.isEmpty())
		return true;
	QString existing;
	if (!FindTableName(database, QStringLiteral("wmd_member"), &existing) || !EnsureMemberTable(database))
		return false;
	QSqlQuery insert(database);
	const QString sql = QStringLiteral("INSERT INTO main.wmd_member (room_name, member_name) "
		"SELECT DISTINCT r.username, n.%1 FROM src.chatroom_member AS m "
		"JOIN src.chat_room AS r ON r.id = m.room_id "
		"JOIN src.name2id AS n ON n.rowid = m.member_id "
		"WHERE n.%1 IS NOT NULL AND n.%1 <> ''")
		.arg(QuoteIdentifier(idColumn));
	return insert.exec(sql);
}

static QString SelfUserNameFromPaths(const QStringList &databasePaths)
{
	for (const QString &path : databasePaths)
	{
		const QStringList segments = QDir::fromNativeSeparators(path).split(QChar('/'));
		for (qsizetype index = 1; index < segments.size(); ++index)
		{
			if (segments.at(index).compare(QStringLiteral("decrypted"), Qt::CaseInsensitive) == 0)
				return segments.at(index - 1);
		}
	}
	return QString();
}

static bool EmbedSelfUserName(QSqlDatabase &database, const QStringList &databasePaths)
{
	const QString selfUserName = SelfUserNameFromPaths(databasePaths);
	if (selfUserName.isEmpty())
		return true;
	QSqlQuery create(database);
	if (!create.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS main.wmd_self (user_name TEXT NOT NULL)")))
		return false;
	QSqlQuery insert(database);
	insert.prepare(QStringLiteral("INSERT INTO main.wmd_self (user_name) VALUES (?)"));
	insert.addBindValue(selfUserName);
	return insert.exec();
}

static bool DedupeSenderNames(QSqlDatabase &database)
{
	QString existing;
	if (!FindTableName(database, QStringLiteral("wmd_sender"), &existing))
		return true;
	QSqlQuery cleanup(database);
	return cleanup.exec(QStringLiteral("DELETE FROM main.wmd_sender WHERE rowid NOT IN ("
	                                   "SELECT MIN(rowid) FROM main.wmd_sender GROUP BY table_name, local_id, user_name)"));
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
	if (IsExternalIdIndex(database, table))
		return true;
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
		{
			++*failedTables;
			succeeded = false;
		}
		else if (tableMerged)
			*merged = true;
	}
	if (succeeded && !EmbedSenderNames(database, tables))
	{
		QSqlQuery drop(database);
		drop.exec(QStringLiteral("DROP TABLE IF EXISTS main.wmd_sender"));
	}
	if (succeeded && !EmbedGroupMembers(database))
	{
		QSqlQuery drop(database);
		drop.exec(QStringLiteral("DROP TABLE IF EXISTS main.wmd_member"));
	}
	if (!EndTransaction(database, succeeded))
		succeeded = false;
	QSqlQuery detach(database);
	if (!detach.exec(QStringLiteral("DETACH DATABASE src")))
		succeeded = false;
	if (!succeeded)
		*merged = false;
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
				{
					++report.failedDatabases;
					JUNUOLOG_WARN("failed to merge '{}'", QFileInfo(sourcePath).fileName().toStdString());
				}
				if (progress)
					progress(static_cast<int>(index + 1), static_cast<int>(databasePaths.size()));
			}
			if (!EmbedSelfUserName(database, databasePaths))
				JUNUOLOG_WARN("the self user name could not be embedded");
			if (!DedupeSenderNames(database))
				JUNUOLOG_WARN("the sender names could not be deduplicated");
			report.succeeded = report.created && report.failedDatabases == 0 && report.failedTables == 0;
			JUNUOLOG_INFO("merge report: created={}, succeeded={}, mergedDatabases={}, failedDatabases={}, failedTables={}", report.created, report.succeeded, report.mergedDatabases, report.failedDatabases, report.failedTables);
			database.close();
		}
	}
	QSqlDatabase::removeDatabase(connectionName);
	return report;
}
