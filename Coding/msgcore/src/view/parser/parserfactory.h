#pragma once

#include <functional>
#include <memory>

#include "view_types.h"
#include "view/database/sqliteconnection.h"
#include "view/parser/databaseparser.h"

class JParserFactory
{
public:
	using Creator = std::function<std::unique_ptr<JDatabaseParser>(JSqliteConnection *connection)>;

	static void registerCreator(WeChatVersion version, Creator creator);
	static std::unique_ptr<JDatabaseParser> createInstance(WeChatVersion version, JSqliteConnection *connection);
};

template <class T> class JParserFactoryItem
{
public:
	explicit JParserFactoryItem(WeChatVersion version)
	{
		JParserFactory::registerCreator(version, [](JSqliteConnection *connection) {
			return std::make_unique<T>(connection);
		});
	}
};
