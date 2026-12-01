#include "view/database/viewlocator.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QVector>

#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.view");

struct JViewCandidate
{
	QString path;
	QString label;
};

static bool IsUsableFile(const QString &path)
{
	const QFileInfo info(path);
	return info.exists() && info.isFile() && info.size() > 0;
}

static QString FromDirectory(const QString &directory)
{
	const QDir dir(directory);
	return dir.filePath(QStringLiteral("merged_db.db"));
}

static void AppendCandidate(QVector<JViewCandidate> *candidates, const QString &path, const QString &label)
{
	if (candidates == nullptr || path.trimmed().isEmpty())
		return;
	JViewCandidate candidate;
	candidate.path = QFileInfo(path).absoluteFilePath();
	candidate.label = label;
	candidates->push_back(candidate);
}

static QString LatestAccountDatabase(const QString &root)
{
	QString best;
	QDateTime bestTime;
	const QDir rootDir(root);
	if (!rootDir.exists())
		return best;
	const QStringList accounts = rootDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
	for (const QString &account : accounts)
	{
		const QString candidate = rootDir.filePath(account + QStringLiteral("/decrypted/merged_db.db"));
		if (!IsUsableFile(candidate))
			continue;
		const QDateTime modified = QFileInfo(candidate).lastModified();
		if (best.isEmpty() || modified > bestTime)
		{
			best = candidate;
			bestTime = modified;
		}
	}
	return best;
}

bool JViewLocator::locate(const QString &explicitPath, const QString &wxidHint, const QString &resultPathHint, JViewLocation *location, QString *errorMessage)
{
	if (location == nullptr)
		return false;
	*location = JViewLocation();
	JUNUOLOG_DEBUG("locating the merged database: explicit='{}', wxid='{}', result='{}'", explicitPath.toStdString(), wxidHint.toStdString(),
	               resultPathHint.toStdString());
	QVector<JViewCandidate> candidates;
	const QString trimmedExplicit = explicitPath.trimmed();
	if (!trimmedExplicit.isEmpty())
	{
		const QFileInfo info(trimmedExplicit);
		if (info.isDir())
			AppendCandidate(&candidates, FromDirectory(trimmedExplicit), QStringLiteral("指定目录"));
		else
			AppendCandidate(&candidates, trimmedExplicit, QStringLiteral("指定文件"));
	}
	if (!resultPathHint.trimmed().isEmpty())
		AppendCandidate(&candidates, FromDirectory(resultPathHint.trimmed()), QStringLiteral("解密结果目录"));
	const QString localRoot = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
	if (!wxidHint.trimmed().isEmpty() && !localRoot.isEmpty())
	{
		const QDir accountDir(localRoot);
		AppendCandidate(&candidates, accountDir.filePath(wxidHint.trimmed() + QStringLiteral("/decrypted/merged_db.db")), QStringLiteral("上次解密账户"));
	}
	if (!localRoot.isEmpty())
		AppendCandidate(&candidates, LatestAccountDatabase(localRoot), QStringLiteral("默认数据目录"));
	const QString appDir = QCoreApplication::applicationDirPath();
	AppendCandidate(&candidates, QDir(appDir).filePath(QStringLiteral("merged_db.db")), QStringLiteral("程序目录"));
	AppendCandidate(&candidates, QDir(QDir::currentPath()).filePath(QStringLiteral("merged_db.db")), QStringLiteral("当前目录"));
	for (const JViewCandidate &candidate : candidates)
	{
		if (!IsUsableFile(candidate.path))
		{
			JUNUOLOG_DEBUG("skipping unusable candidate '{}' ({})", candidate.path.toStdString(), candidate.label.toStdString());
			continue;
		}
		location->path = candidate.path;
		location->sourceLabel = candidate.label;
		JUNUOLOG_INFO("located the merged database '{}' ({})", candidate.path.toStdString(), candidate.label.toStdString());
		return true;
	}
	if (errorMessage != nullptr)
		*errorMessage = QStringLiteral("未找到已解密的合并数据库（merged_db.db），请先完成解密或手动选择文件");
	JUNUOLOG_WARN("no merged database was found in any of the {} candidate locations", static_cast<int>(candidates.size()));
	return false;
}
