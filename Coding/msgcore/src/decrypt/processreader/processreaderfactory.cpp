#include "decrypt/processreader/processreaderfactory.h"

#include <QHash>

static QHash<WeChatVersion, JWeChatProcessReaderFactoryItemBase *> &FactoryCollection()
{
	static QHash<WeChatVersion, JWeChatProcessReaderFactoryItemBase *> s_collection;
	return s_collection;
}

JWeChatProcessReaderFactoryItemBase::JWeChatProcessReaderFactoryItemBase(WeChatVersion version)
    : m_version(version)
{
	JWeChatProcessReaderFactory::registerItem(this);
}

JWeChatProcessReaderFactoryItemBase::~JWeChatProcessReaderFactoryItemBase()
{
	JWeChatProcessReaderFactory::unregisterItem(this);
}

std::unique_ptr<IWeChatProcessReader> JWeChatProcessReaderFactory::createInstance(WeChatVersion version)
{
	JWeChatProcessReaderFactoryItemBase *item = FactoryCollection().value(version);
	if (!item)
		return nullptr;
	return item->createInstance();
}

void JWeChatProcessReaderFactory::registerItem(JWeChatProcessReaderFactoryItemBase *item)
{
	if (!item)
		return;
	FactoryCollection().insert(item->m_version, item);
}

void JWeChatProcessReaderFactory::unregisterItem(JWeChatProcessReaderFactoryItemBase *item)
{
	if (!item)
		return;
	FactoryCollection().remove(item->m_version);
}
