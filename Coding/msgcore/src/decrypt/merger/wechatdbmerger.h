#pragma once

#include <QString>
#include <QStringList>

#include <functional>

struct JMergeReport
{
	bool created = false;
	bool succeeded = false;
	int mergedDatabases = 0;
	int failedDatabases = 0;
	int failedTables = 0;
};

class JWeChatDBMerger
{
public:
	static JMergeReport merge(const QStringList &databasePaths, const QString &outputPath, const std::function<void(int, int)> &progress);
};
