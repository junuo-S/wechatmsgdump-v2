#include "decrypt/decryptor/decryptorfactory.h"

#include <QHash>

static QHash<WeChatVersion, JWeChatDBDecryptorFactoryItemBase *> &FactoryCollection()
{
	static QHash<WeChatVersion, JWeChatDBDecryptorFactoryItemBase *> *s_collection = new QHash<WeChatVersion, JWeChatDBDecryptorFactoryItemBase *>();
	return *s_collection;
}

JWeChatDBDecryptorFactoryItemBase::JWeChatDBDecryptorFactoryItemBase(WeChatVersion version)
    : m_version(version)
{
	JWeChatDBDecryptorFactory::registerItem(this);
}

JWeChatDBDecryptorFactoryItemBase::~JWeChatDBDecryptorFactoryItemBase()
{
	JWeChatDBDecryptorFactory::unregisterItem(this);
}

std::unique_ptr<IWeChatDBDecryptor> JWeChatDBDecryptorFactory::createInstance(WeChatVersion version)
{
	JWeChatDBDecryptorFactoryItemBase *item = FactoryCollection().value(version);
	if (!item)
		return nullptr;
	return item->createInstance();
}

void JWeChatDBDecryptorFactory::registerItem(JWeChatDBDecryptorFactoryItemBase *item)
{
	if (!item)
		return;
	FactoryCollection().insert(item->m_version, item);
}

void JWeChatDBDecryptorFactory::unregisterItem(JWeChatDBDecryptorFactoryItemBase *item)
{
	if (!item)
		return;
	FactoryCollection().remove(item->m_version);
}
