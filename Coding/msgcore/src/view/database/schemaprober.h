#pragma once

#include <QString>
#include <QStringList>

#include <cstdint>

#include "core_types.h"
#include "view/database/sqliteconnection.h"

struct JSchemaProfile
{
	WeChatVersion version = WeChatVersion::UnknownVersion;
	QString versionLabel;
	QStringList tables;
	std::uint32_t messageTableCount = 0;
	bool hasSessions = false;
	bool hasContacts = false;
	bool hasAvatars = false;
	bool hasGroupMembers = false;
	bool hasSearch = false;
};

class JSchemaProber
{
public:
	static bool probe(JSqliteConnection &connection, JSchemaProfile *profile, QString *errorMessage);
	static QString messageTablePrefix();
};
