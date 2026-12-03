#include "view/parser/parserfactory.h"

#include <QHash>

#include <utility>

static QHash<WeChatVersion, JParserFactory::Creator> &CreatorCollection()
{
	static QHash<WeChatVersion, JParserFactory::Creator> *s_collection = new QHash<WeChatVersion, JParserFactory::Creator>();
	return *s_collection;
}

void JParserFactory::registerCreator(WeChatVersion version, Creator creator)
{
	CreatorCollection().insert(version, std::move(creator));
}

std::unique_ptr<JDatabaseParser> JParserFactory::createInstance(WeChatVersion version, JSqliteConnection *connection)
{
	if (connection == nullptr)
		return nullptr;
	const auto iterator = CreatorCollection().constFind(version);
	if (iterator == CreatorCollection().constEnd() || !iterator.value())
		return nullptr;
	return iterator.value()(connection);
}
