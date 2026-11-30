#include "view/database/schemaprober.h"

#include <QSet>

static bool HasColumns(JSqliteConnection &connection, const QString &table, const QStringList &columns, bool *result, QString *errorMessage)
{
	if (result == nullptr)
		return false;
	*result = false;
	QStringList existing;
	if (!connection.getColumnNames(table, &existing, errorMessage))
		return false;
	const QSet<QString> existingSet(existing.cbegin(), existing.cend());
	for (const QString &column : columns)
	{
		if (!existingSet.contains(column))
			return true;
	}
	*result = true;
	return true;
}

static bool DetectV39(JSqliteConnection &connection, const QSet<QString> &tableSet, bool *result, QString *errorMessage)
{
	if (result == nullptr)
		return false;
	*result = false;
	if (!tableSet.contains(QStringLiteral("MSG")))
		return true;
	bool complete = false;
	const QStringList required = {QStringLiteral("Type"), QStringLiteral("SubType"), QStringLiteral("IsSender"),
		QStringLiteral("CreateTime"), QStringLiteral("StrTalker"), QStringLiteral("StrContent")};
	if (!HasColumns(connection, QStringLiteral("MSG"), required, &complete, errorMessage))
		return false;
	if (!complete)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("数据库结构不完整（MSG 表缺少必要列）");
		return false;
	}
	*result = true;
	return true;
}

static bool DetectV4(JSqliteConnection &connection, const QSet<QString> &tableSet, std::uint32_t messageTableCount, bool *result, QString *errorMessage)
{
	if (result == nullptr)
		return false;
	*result = false;
	const bool hasSessionTable = tableSet.contains(QStringLiteral("SessionTable"));
	const bool hasContact = tableSet.contains(QStringLiteral("contact"));
	const bool hasName2Id = tableSet.contains(QStringLiteral("name2id"));
	if (!hasSessionTable || !hasContact || !hasName2Id)
		return true;
	if (messageTableCount == 0)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("数据库结构不完整（缺少消息表）");
		return false;
	}
	bool complete = false;
	const QStringList sessionColumns = {QStringLiteral("username"), QStringLiteral("last_timestamp"), QStringLiteral("sort_timestamp")};
	if (!HasColumns(connection, QStringLiteral("SessionTable"), sessionColumns, &complete, errorMessage))
		return false;
	if (!complete)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("数据库结构不完整（SessionTable 缺少必要列）");
		return false;
	}
	const QStringList contactColumns = {QStringLiteral("id"), QStringLiteral("username")};
	if (!HasColumns(connection, QStringLiteral("contact"), contactColumns, &complete, errorMessage))
		return false;
	if (!complete)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("数据库结构不完整（contact 表缺少必要列）");
		return false;
	}
	*result = true;
	return true;
}

static QString FirstMessageTable(const QStringList &tables)
{
	for (const QString &table : tables)
	{
		if (table.startsWith(JSchemaProber::messageTablePrefix()))
			return table;
	}
	return QString();
}

bool JSchemaProber::probe(JSqliteConnection &connection, JSchemaProfile *profile, QString *errorMessage)
{
	if (profile == nullptr)
		return false;
	*profile = JSchemaProfile();
	QStringList tables;
	if (!connection.getTableNames(&tables, errorMessage))
		return false;
	profile->tables = tables;
	const QSet<QString> tableSet(tables.cbegin(), tables.cend());
	std::uint32_t messageTableCount = 0;
	for (const QString &table : tables)
	{
		if (table.startsWith(messageTablePrefix()))
			++messageTableCount;
	}
	profile->messageTableCount = messageTableCount;
	bool v39 = false;
	if (!DetectV39(connection, tableSet, &v39, errorMessage))
		return false;
	if (v39)
	{
		profile->version = WeChatVersion::V39Version;
		profile->versionLabel = QStringLiteral("微信 3.9");
		profile->hasSessions = tableSet.contains(QStringLiteral("Session"));
		profile->hasContacts = tableSet.contains(QStringLiteral("Contact"));
		profile->hasGroupMembers = tableSet.contains(QStringLiteral("ChatRoom"));
		profile->hasSearch = true;
		return true;
	}
	bool v4 = false;
	if (!DetectV4(connection, tableSet, messageTableCount, &v4, errorMessage))
		return false;
	if (v4)
	{
		const QString messageTable = FirstMessageTable(tables);
		bool complete = false;
		const QStringList messageColumns = {QStringLiteral("local_id"), QStringLiteral("local_type"),
			QStringLiteral("create_time"), QStringLiteral("message_content")};
		if (!HasColumns(connection, messageTable, messageColumns, &complete, errorMessage))
			return false;
		if (!complete)
		{
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("数据库结构不完整（消息表缺少必要列）");
			return false;
		}
		profile->version = WeChatVersion::V4Version;
		profile->versionLabel = QStringLiteral("微信 4.x");
		profile->hasSessions = true;
		profile->hasContacts = true;
		profile->hasAvatars = tableSet.contains(QStringLiteral("head_image"));
		profile->hasGroupMembers = tableSet.contains(QStringLiteral("chat_room")) && tableSet.contains(QStringLiteral("chatroom_member"));
		profile->hasSearch = true;
		return true;
	}
	if (errorMessage != nullptr)
		*errorMessage = QStringLiteral("暂不支持该数据库版本，仅支持微信 3.9 与 4.x 合并库");
	return false;
}

QString JSchemaProber::messageTablePrefix()
{
	return QStringLiteral("Msg_");
}
