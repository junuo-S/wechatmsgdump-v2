#include "view/database/sqliteconnection.h"

#include <QAtomicInt>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QVariant>

static QAtomicInt gs_connectionSeed{0};

static QString BuildConnectionName()
{
	const int seed = gs_connectionSeed.fetchAndAddRelaxed(1);
	return QStringLiteral("wmd_view_%1_%2").arg(reinterpret_cast<quintptr>(QThread::currentThreadId())).arg(seed);
}

static QString QuoteIdentifier(const QString &identifier)
{
	QString quoted = identifier;
	quoted.replace(QLatin1Char('"'), QStringLiteral("\"\""));
	return QLatin1Char('"') + quoted + QLatin1Char('"');
}

static QString ToImmutableUri(const QString &path)
{
	QString normalized = QFileInfo(path).absoluteFilePath();
	normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
	return QStringLiteral("file:") + normalized + QStringLiteral("?immutable=1");
}

JSqliteConnection::JSqliteConnection() = default;

JSqliteConnection::~JSqliteConnection()
{
	close();
}

bool JSqliteConnection::open(const QString &path, QString *errorMessage)
{
	close();
	const QFileInfo info(path);
	if (!info.exists() || !info.isFile() || !info.isReadable())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("找不到数据库文件或无权读取");
		return false;
	}
	if (!hasSqliteHeader(path))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("该文件不是已解密的微信数据库");
		return false;
	}
	m_connectionName = BuildConnectionName();
	QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
	database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_OPEN_URI"));
	database.setDatabaseName(ToImmutableUri(path));
	bool opened = database.open();
	if (!opened)
	{
		database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
		database.setDatabaseName(info.absoluteFilePath());
		opened = database.open();
	}
	if (!opened)
	{
		database.close();
		QSqlDatabase::removeDatabase(m_connectionName);
		m_connectionName.clear();
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("无法打开数据库文件，可能已损坏或被占用");
		return false;
	}
	m_database = database;
	m_open = true;
	m_filePath = info.absoluteFilePath();
	QSqlQuery pragma(m_database);
	pragma.exec(QStringLiteral("PRAGMA temp_store=MEMORY"));
	return true;
}

void JSqliteConnection::close()
{
	if (m_connectionName.isEmpty())
		return;
	m_database.close();
	m_database = QSqlDatabase();
	QSqlDatabase::removeDatabase(m_connectionName);
	m_connectionName.clear();
	m_filePath.clear();
	m_open = false;
}

bool JSqliteConnection::isOpen() const
{
	return m_open;
}

QSqlDatabase JSqliteConnection::database() const
{
	return m_database;
}

QString JSqliteConnection::filePath() const
{
	return m_filePath;
}

bool JSqliteConnection::hasTable(const QString &table, bool *result, QString *errorMessage) const
{
	if (result == nullptr)
		return false;
	*result = false;
	QSqlQuery query(m_database);
	query.prepare(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = ? LIMIT 1"));
	query.addBindValue(table);
	if (!query.exec())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取数据库结构失败");
		return false;
	}
	*result = query.next();
	return true;
}

bool JSqliteConnection::getTableNames(QStringList *tables, QString *errorMessage) const
{
	if (tables == nullptr)
		return false;
	tables->clear();
	QSqlQuery query(m_database);
	if (!query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%' ORDER BY name")))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取数据库结构失败");
		return false;
	}
	while (query.next())
		tables->append(query.value(0).toString());
	return true;
}

bool JSqliteConnection::getColumnNames(const QString &table, QStringList *columns, QString *errorMessage) const
{
	if (columns == nullptr)
		return false;
	columns->clear();
	QSqlQuery query(m_database);
	query.prepare(QStringLiteral("SELECT name FROM pragma_table_info(?)"));
	query.addBindValue(table);
	if (!query.exec())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("读取数据库结构失败");
		return false;
	}
	while (query.next())
		columns->append(query.value(0).toString());
	return true;
}

bool JSqliteConnection::getRowCount(const QString &table, std::int64_t *count, QString *errorMessage) const
{
	if (count == nullptr)
		return false;
	QSqlQuery query(m_database);
	if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM ") + QuoteIdentifier(table)))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("统计数据行数失败");
		return false;
	}
	if (!query.next())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("统计数据行数失败");
		return false;
	}
	*count = query.value(0).toLongLong();
	return true;
}

bool JSqliteConnection::hasSqliteHeader(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return false;
	const QByteArray header = file.read(16);
	return header == QByteArray("SQLite format 3\0", 16);
}
