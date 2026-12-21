#include "core/core_module.h"

JCoreModule::JCoreModule(const QString &libraryPath)
    : m_library(libraryPath)
{
}

bool JCoreModule::load()
{
	if (m_application)
		return true;
	if (!m_library.load())
	{
		m_errorString = QStringLiteral("Failed to load the core module '%1': %2").arg(m_library.fileName(), m_library.errorString());
		return false;
	}
	using JCoreEntryFactory = IJCoreEntry *(*)();
	const JCoreEntryFactory entryFactory = reinterpret_cast<JCoreEntryFactory>(m_library.resolve("GetCoreEntry"));
	if (entryFactory == nullptr)
	{
		m_errorString = QStringLiteral("The core module '%1' does not export GetCoreEntry: %2").arg(m_library.fileName(), m_library.errorString());
		m_library.unload();
		return false;
	}
	ComPtr<IJCoreEntry> entry;
	entry.Attach(entryFactory());
	if (!entry)
	{
		m_errorString = QStringLiteral("GetCoreEntry returned a null entry from '%1'").arg(m_library.fileName());
		m_library.unload();
		return false;
	}
	const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
	entry.Reset();
	if (!application)
	{
		m_errorString = QStringLiteral("The core module '%1' does not expose a core application").arg(m_library.fileName());
		m_library.unload();
		return false;
	}
	const char *versionText = application->getVersion();
	m_version = versionText == nullptr ? QString() : QString::fromUtf8(versionText);
	m_application = application;
	m_errorString.clear();
	return true;
}

bool JCoreModule::isLoaded() const
{
	return m_application != nullptr;
}

QString JCoreModule::errorString() const
{
	return m_errorString;
}

QString JCoreModule::version() const
{
	return m_version;
}

ComPtr<IJWeChatDBDecryptManager> JCoreModule::decryptManager() const
{
	if (!m_application)
		return ComPtr<IJWeChatDBDecryptManager>();
	return ComPtr<IJWeChatDBDecryptManager>(m_application->getDecryptManager());
}

ComPtr<IJWeChatDBViewManager> JCoreModule::viewManager() const
{
	if (!m_application)
		return ComPtr<IJWeChatDBViewManager>();
	return ComPtr<IJWeChatDBViewManager>(m_application->getViewManager());
}

ComPtr<IJViewPresenter> JCoreModule::viewPresenter() const
{
	if (!m_application)
		return ComPtr<IJViewPresenter>();
	return ComPtr<IJViewPresenter>(m_application->getViewPresenter());
}
