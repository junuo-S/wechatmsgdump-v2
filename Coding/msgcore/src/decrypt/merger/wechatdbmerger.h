#pragma once

#include <QString>
#include <QStringList>

#include <functional>

class JWeChatDBMerger
{
public:
	static bool merge(const QStringList &databasePaths, const QString &outputPath, const std::function<void(int, int)> &progress);
};
