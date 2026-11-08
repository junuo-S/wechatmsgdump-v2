#include "decrypt/processreader/wechatprocessreaderv4.h"

#include <QDir>
#include <QFileInfo>

#include "decrypt/processreader/processreaderfactory.h"

static bool IsVersionText(const QString &text)
{
	int partCount = 0;
	bool digital = false;
	for (const QChar ch : text)
	{
		if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))
		{
			digital = true;
			continue;
		}
		if (ch == QLatin1Char('.'))
		{
			if (!digital)
				return false;
			++partCount;
			digital = false;
			continue;
		}
		return false;
	}
	return digital && partCount == 3;
}

static QString FindVersionInPath(const QString &path)
{
	const QStringList parts = path.split(QLatin1Char('\\'));
	for (const QString &part : parts)
	{
		if (IsVersionText(part))
			return part;
	}
	return QString();
}

static QString StripAccountSuffix(const QString &directoryName)
{
	if (directoryName.size() > 5 && directoryName.at(directoryName.size() - 5) == QLatin1Char('_'))
	{
		bool allHex = true;
		for (qsizetype i = directoryName.size() - 4; i < directoryName.size(); ++i)
		{
			const QChar ch = directoryName.at(i);
			const bool isHex = (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) || (ch >= QLatin1Char('a') && ch <= QLatin1Char('f')) ||
			                   (ch >= QLatin1Char('A') && ch <= QLatin1Char('F'));
			if (!isHex)
			{
				allHex = false;
				break;
			}
		}
		if (allHex)
			return directoryName.left(directoryName.size() - 5);
	}
	return directoryName;
}

const wchar_t *JWeChatProcessReaderV4::processFileName() const
{
	return L"Weixin.exe";
}

QString JWeChatProcessReaderV4::resolveVersionText(const ProcessCapture &capture) const
{
	const QString versionText = FindVersionInPath(capture.executable);
	if (!versionText.isEmpty())
		return versionText;
	return capture.fileVersion;
}

QString JWeChatProcessReaderV4::resolveInstallPath(const ProcessCapture &capture, const QString &versionText) const
{
	const QFileInfo executableInfo(capture.executable);
	const QFileInfo parentInfo(executableInfo.absolutePath());
	if (!versionText.isEmpty() && parentInfo.fileName() == versionText)
		return QDir::toNativeSeparators(parentInfo.absolutePath());
	return QDir::toNativeSeparators(parentInfo.absoluteFilePath());
}

QString JWeChatProcessReaderV4::resolveDataRoot(const ProcessCapture &capture) const
{
	return firstDatabaseRoot(capture.openFiles, QStringLiteral("\\db_storage\\"));
}

QString JWeChatProcessReaderV4::resolveAccountId(const QString &dataRoot) const
{
	return StripAccountSuffix(QFileInfo(dataRoot).fileName());
}

std::optional<QByteArray> JWeChatProcessReaderV4::readKey(const ProcessCapture &) const
{
	return std::nullopt;
}

DECLAREFACTORY_PROCESS_READER(WeChatVersion::V41Version, JWeChatProcessReaderV4, JWeChatProcessReaderV4ForV41);
DECLAREFACTORY_PROCESS_READER(WeChatVersion::V42Version, JWeChatProcessReaderV4, JWeChatProcessReaderV4ForV42);
