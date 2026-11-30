#pragma once

#include <memory>

#include "view_types.h"
#include "view/database/sqliteconnection.h"
#include "view/parser/databaseparser.h"

class JParserFactory
{
public:
	static std::unique_ptr<JDatabaseParser> createInstance(WeChatVersion version, JSqliteConnection *connection);
};
