#pragma once

#include <QString>

#include <cstdint>

class JTextUtil
{
public:
	static QString truncate(const QString &text, int maxCodePoints);
	static QString formatFileSize(std::int64_t bytes);
	static QString formatDuration(std::int64_t milliseconds);
};
