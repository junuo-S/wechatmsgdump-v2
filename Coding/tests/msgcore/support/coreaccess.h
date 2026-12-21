#pragma once

#include "core_interface.h"

extern "C" IJCoreEntry *GetCoreEntry();

namespace JTestCore
{
inline ComPtr<IJCoreEntry> CreateEntry()
{
	ComPtr<IJCoreEntry> entry;
	entry.Attach(GetCoreEntry());
	return entry;
}

inline ComPtr<IJCoreApplication> Application()
{
	const ComPtr<IJCoreEntry> entry = CreateEntry();
	if (!entry)
		return {};
	const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
	return application;
}

inline ComPtr<IJWeChatDBDecryptManager> DecryptManager()
{
	const ComPtr<IJCoreApplication> application = Application();
	if (!application)
		return {};
	const ComPtr<IJWeChatDBDecryptManager> manager(application->getDecryptManager());
	return manager;
}

inline ComPtr<IJWeChatDBViewManager> ViewManager()
{
	const ComPtr<IJCoreApplication> application = Application();
	if (!application)
		return {};
	const ComPtr<IJWeChatDBViewManager> manager(application->getViewManager());
	return manager;
}

inline ComPtr<IJViewPresenter> ViewPresenter()
{
	const ComPtr<IJCoreApplication> application = Application();
	if (!application)
		return {};
	const ComPtr<IJViewPresenter> presenter(application->getViewPresenter());
	return presenter;
}
}
