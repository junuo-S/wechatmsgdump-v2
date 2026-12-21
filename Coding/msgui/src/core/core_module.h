#pragma once

#include <QLibrary>
#include <QString>

#include "core_interface.h"

class JCoreModule
{
public:
	explicit JCoreModule(const QString &libraryPath);

	bool load();
	bool isLoaded() const;
	QString errorString() const;
	QString version() const;
	ComPtr<IJWeChatDBDecryptManager> decryptManager() const;
	ComPtr<IJWeChatDBViewManager> viewManager() const;
	ComPtr<IJViewPresenter> viewPresenter() const;

private:
	QLibrary m_library;
	ComPtr<IJCoreApplication> m_application;
	QString m_version;
	QString m_errorString;
};
