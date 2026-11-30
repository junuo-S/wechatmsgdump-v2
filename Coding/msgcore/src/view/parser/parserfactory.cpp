#include "view/parser/parserfactory.h"

#include "view/parser/parserv3.h"
#include "view/parser/parserv4.h"

std::unique_ptr<JDatabaseParser> JParserFactory::createInstance(WeChatVersion version, JSqliteConnection *connection)
{
	if (connection == nullptr)
		return nullptr;
	switch (version)
	{
	case WeChatVersion::V39Version:
		return std::make_unique<JParserV3>(connection);
	case WeChatVersion::V4Version:
		return std::make_unique<JParserV4>(connection);
	default:
		return nullptr;
	}
}
