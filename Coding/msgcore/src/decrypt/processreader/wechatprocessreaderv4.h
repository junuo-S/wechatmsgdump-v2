#pragma once

#include <QString>

#include "decrypt/processreader/abstractwechatprocessreader.h"

class JWeChatProcessReaderV4 : public AbstractWeChatProcessReader
{
protected:
	const wchar_t *processFileName() const override;
	QString resolveVersionText(const ProcessCapture &capture) const override;
	QString resolveInstallPath(const ProcessCapture &capture, const QString &versionText) const override;
	QString resolveDataRoot(const ProcessCapture &capture) const override;
	QString resolveAccountId(const QString &dataRoot) const override;
	std::optional<QByteArray> readKey(const ProcessCapture &capture) const override;
};
