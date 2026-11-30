#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QStringList>

#include <cstdint>

class JSqliteConnection
{
public:
	JSqliteConnection();
	~JSqliteConnection();

	JSqliteConnection(const JSqliteConnection &) = delete;
	JSqliteConnection &operator=(const JSqliteConnection &) = delete;

	bool open(const QString &path, QString *errorMessage);
	void close();
	bool isOpen() const;

	QSqlDatabase database() const;
	QString filePath() const;

	bool hasTable(const QString &table, bool *result, QString *errorMessage) const;
	bool getTableNames(QStringList *tables, QString *errorMessage) const;
	bool getColumnNames(const QString &table, QStringList *columns, QString *errorMessage) const;
	bool getRowCount(const QString &table, std::int64_t *count, QString *errorMessage) const;

	static bool hasSqliteHeader(const QString &path);

private:
	QString m_connectionName;
	QString m_filePath;
	QSqlDatabase m_database;
	bool m_open = false;
};
