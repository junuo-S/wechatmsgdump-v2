#include "decrypt/processreader/wechatprocessreaderv3.h"

#include <QDir>
#include <QFileInfo>

#include "decrypt/processreader/processreaderfactory.h"

const wchar_t *JWeChatProcessReaderV3::processFileName() const
{
	return L"WeChat.exe";
}

QString JWeChatProcessReaderV3::resolveVersionText(const ProcessCapture &capture) const
{
	return capture.fileVersion;
}

QString JWeChatProcessReaderV3::resolveInstallPath(const ProcessCapture &capture, const QString &) const
{
	return QDir::toNativeSeparators(QFileInfo(capture.executable).absolutePath());
}

QString JWeChatProcessReaderV3::resolveDataRoot(const ProcessCapture &capture) const
{
	const QString dataRoot = firstDatabaseRoot(capture.openFiles, QStringLiteral("\\Msg\\"));
	if (!dataRoot.isEmpty())
		return dataRoot;
	for (const QString &openFile : capture.openFiles)
	{
		if (openFile.endsWith(QStringLiteral(".db")) && openFile.contains(QStringLiteral("\\WeChat Files\\")))
			return QDir::toNativeSeparators(QFileInfo(openFile).absolutePath());
	}
	return QString();
}

QString JWeChatProcessReaderV3::resolveAccountId(const QString &dataRoot) const
{
	return QFileInfo(dataRoot).fileName();
}

DECLAREFACTORY_PROCESS_READER(WeChatVersion::V39Version, JWeChatProcessReaderV3, JWeChatProcessReaderV3);
