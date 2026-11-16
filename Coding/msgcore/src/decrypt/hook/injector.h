#pragma once

#include <QString>

#include <cstdint>

class JProcessInjector
{
public:
	static bool inject(std::uint32_t processId, const QString &modulePath, QString *errorMessage);
};
