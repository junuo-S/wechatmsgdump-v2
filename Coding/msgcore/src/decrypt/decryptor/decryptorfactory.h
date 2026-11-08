#pragma once

#include <memory>

#include "decrypt/decryptor/iwechatdbdecryptor.h"
#include "decrypt/processreader/iwechatprocessreader.h"

class JWeChatDBDecryptorFactoryItemBase;

class JWeChatDBDecryptorFactory
{
public:
	static std::unique_ptr<IWeChatDBDecryptor> createInstance(WeChatVersion version);

private:
	static void registerItem(JWeChatDBDecryptorFactoryItemBase *item);
	static void unregisterItem(JWeChatDBDecryptorFactoryItemBase *item);
	friend class JWeChatDBDecryptorFactoryItemBase;
};

class JWeChatDBDecryptorFactoryItemBase
{
public:
	explicit JWeChatDBDecryptorFactoryItemBase(WeChatVersion version);
	virtual ~JWeChatDBDecryptorFactoryItemBase();
	virtual std::unique_ptr<IWeChatDBDecryptor> createInstance() = 0;

	WeChatVersion m_version;
};

template <class T> class JWeChatDBDecryptorFactoryItem : public JWeChatDBDecryptorFactoryItemBase
{
public:
	explicit JWeChatDBDecryptorFactoryItem(WeChatVersion version)
	    : JWeChatDBDecryptorFactoryItemBase(version)
	{
	}

	std::unique_ptr<IWeChatDBDecryptor> createInstance() override
	{
		return std::make_unique<T>();
	}
};

#define DECLAREFACTORY_DB_DECRYPTOR(version, Class, Tag) JWeChatDBDecryptorFactoryItem<Class> gs_##Tag##_factory(version)
