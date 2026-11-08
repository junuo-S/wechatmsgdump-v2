#pragma once

#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

#include "decrypt/processreader/iwechatprocessreader.h"

class AbstractWeChatProcessReader : public IWeChatProcessReader
{
public:
	std::optional<WeChatProcessInfo> read() const final;
	std::optional<QByteArray> readKey() const final;

protected:
	struct ProcessCapture
	{
		std::uint32_t pid = 0;
		QString executable;
		QString fileVersion;
		QStringList openFiles;
	};

	virtual std::optional<ProcessCapture> capture() const;

	virtual const wchar_t *processFileName() const = 0;
	virtual QString resolveVersionText(const ProcessCapture &capture) const = 0;
	virtual QString resolveInstallPath(const ProcessCapture &capture, const QString &versionText) const = 0;
	virtual QString resolveDataRoot(const ProcessCapture &capture) const = 0;
	virtual QString resolveAccountId(const QString &dataRoot) const = 0;
	virtual std::optional<QByteArray> readKey(const ProcessCapture &capture) const = 0;

	static WeChatVersion parseVersion(const QString &text);
	static QString firstDatabaseRoot(const QStringList &openFiles, const QString &segment);
};
