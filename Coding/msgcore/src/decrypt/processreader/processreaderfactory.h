#pragma once

#include <memory>

#include "decrypt/processreader/iwechatprocessreader.h"

class JWeChatProcessReaderFactoryItemBase;

class JWeChatProcessReaderFactory
{
public:
	static std::unique_ptr<IWeChatProcessReader> createInstance(WeChatVersion version);

private:
	static void registerItem(JWeChatProcessReaderFactoryItemBase *item);
	static void unregisterItem(JWeChatProcessReaderFactoryItemBase *item);
	friend class JWeChatProcessReaderFactoryItemBase;
};

class JWeChatProcessReaderFactoryItemBase
{
public:
	explicit JWeChatProcessReaderFactoryItemBase(WeChatVersion version);
	virtual ~JWeChatProcessReaderFactoryItemBase();
	virtual std::unique_ptr<IWeChatProcessReader> createInstance() = 0;

	WeChatVersion m_version;
};

template <class T> class JWeChatProcessReaderFactoryItem : public JWeChatProcessReaderFactoryItemBase
{
public:
	explicit JWeChatProcessReaderFactoryItem(WeChatVersion version)
	    : JWeChatProcessReaderFactoryItemBase(version)
	{
	}

	std::unique_ptr<IWeChatProcessReader> createInstance() override
	{
		return std::make_unique<T>();
	}
};

#define DECLAREFACTORY_PROCESS_READER(version, Class, Tag) JWeChatProcessReaderFactoryItem<Class> gs_##Tag##_factory(version)
