#include "decrypt/processreader/abstractwechatprocessreader.h"

#include <QDir>
#include <QSettings>

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <winver.h>

#include "junuobase/core.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>

static DWORD FindWindowProcessId(const std::vector<junuo::base::process::ProcessId> &processIds)
{
	for (const junuo::base::process::ProcessId windowProcessId : junuo::base::process::VisibleWindowIds())
	{
		if (std::find(processIds.begin(), processIds.end(), windowProcessId) != processIds.end())
			return windowProcessId;
	}
	return 0;
}

static QString QueryExecutablePath(DWORD pid)
{
	return QString::fromStdWString(junuo::base::process::ExecutablePath(pid));
}

static QString QueryFileVersion(const QString &path)
{
	return QString::fromStdString(junuo::base::process::FileVersion(path.toStdWString()));
}

static QStringList QueryOpenFiles(DWORD pid)
{
	QStringList paths;
	for (const std::wstring &file : junuo::base::process::OpenFiles(pid))
		paths.append(QString::fromStdWString(file));
	return paths;
}

static std::vector<junuo::base::process::ProcessId> GetProcessIdsByName(const wchar_t *processName)
{
	return junuo::base::process::FindIds(processName);
}

static std::unordered_map<junuo::base::process::ProcessId, junuo::base::process::ProcessId> GetProcessParents(const wchar_t *processName)
{
	return junuo::base::process::Parents(processName);
}

std::optional<AbstractWeChatProcessReader::ProcessCapture> AbstractWeChatProcessReader::capture() const
{
	const std::vector<junuo::base::process::ProcessId> processIds = GetProcessIdsByName(processFileName());
	if (processIds.empty())
		return std::nullopt;
	const DWORD windowProcessId = FindWindowProcessId(processIds);
	const auto parents = GetProcessParents(processFileName());
	ProcessCapture bestCapture;
	qsizetype bestScore = -1;
	for (const DWORD processId : processIds)
	{
		QString executable = QueryExecutablePath(processId);
		if (executable.isEmpty())
			continue;
		ProcessCapture candidate;
		candidate.pid = processId;
		candidate.executable = std::move(executable);
		candidate.fileVersion = QueryFileVersion(candidate.executable);
		candidate.openFiles = QueryOpenFiles(processId);
		qsizetype score = 0;
		for (const QString &openFile : candidate.openFiles)
		{
			if (openFile.contains(QStringLiteral("db_storage"), Qt::CaseInsensitive))
				++score;
		}
		qsizetype childCount = 0;
		for (const auto &entry : parents)
		{
			if (entry.second == processId)
				++childCount;
		}
		score += childCount * 100;
		if (processId == windowProcessId)
			score += 1000;
		if (score > bestScore)
		{
			bestScore = score;
			bestCapture = std::move(candidate);
		}
	}
	if (bestCapture.executable.isEmpty())
		return std::nullopt;
	return bestCapture;
}

std::optional<WeChatProcessInfo> AbstractWeChatProcessReader::read() const
{
	const std::optional<ProcessCapture> processCapture = capture();
	if (!processCapture)
		return std::nullopt;
	const QString versionText = resolveVersionText(*processCapture);
	WeChatProcessInfo info;
	info.pid = processCapture->pid;
	info.executable = processCapture->executable;
	info.versionText = versionText;
	info.version = parseVersion(versionText);
	info.installPath = resolveInstallPath(*processCapture, versionText);
	QString dataRoot = resolveDataRoot(*processCapture);
	if (dataRoot.isEmpty())
	{
		QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("wechatmsgdump"), QStringLiteral("wechatmsgdump"));
		const QString cached = settings.value(QStringLiteral("wechat/dataRoot")).toString();
		if (!cached.isEmpty() && QDir(cached).exists(QStringLiteral("db_storage")))
			dataRoot = cached;
	}
	else
	{
		QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("wechatmsgdump"), QStringLiteral("wechatmsgdump"));
		settings.setValue(QStringLiteral("wechat/dataRoot"), dataRoot);
	}
	if (!dataRoot.isEmpty())
	{
		info.dataPath = dataRoot;
		info.wxid = resolveAccountId(dataRoot);
	}
	return info;
}

std::optional<QByteArray> AbstractWeChatProcessReader::readKey() const
{
	const std::optional<ProcessCapture> processCapture = capture();
	if (!processCapture)
		return std::nullopt;
	return readKey(*processCapture);
}

WeChatVersion AbstractWeChatProcessReader::parseVersion(const QString &text)
{
	const QStringList parts = text.split(QLatin1Char('.'));
	if (parts.size() < 3 || parts.size() > 4)
		return WeChatVersion::UnknownVersion;
	int values[4]{0, 0, 0, 0};
	for (qsizetype index = 0; index < parts.size(); ++index)
	{
		bool ok = false;
		values[index] = parts.at(index).toInt(&ok);
		if (!ok || values[index] < 0)
			return WeChatVersion::UnknownVersion;
	}
	if (values[0] == 3 && values[1] == 9)
		return WeChatVersion::V39Version;
	if (values[0] == 4)
		return WeChatVersion::V4Version;
	return WeChatVersion::UnknownVersion;
}

QString AbstractWeChatProcessReader::firstDatabaseRoot(const QStringList &openFiles, const QString &segment)
{
	for (const QString &openFile : openFiles)
	{
		if (!openFile.endsWith(QStringLiteral(".db")))
			continue;
		const qsizetype position = openFile.indexOf(segment);
		if (position <= 0)
			continue;
		return openFile.left(position);
	}
	return QString();
}
