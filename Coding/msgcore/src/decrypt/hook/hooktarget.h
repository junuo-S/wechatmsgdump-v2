#pragma once

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <optional>

struct JHookTarget
{
	std::uint64_t aesRva = 0;
	QByteArray prologue;
};

class JHookTargetResolver
{
public:
	static std::optional<JHookTarget> resolve(const QString &versionText);
};
