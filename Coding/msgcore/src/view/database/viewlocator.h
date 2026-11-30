#pragma once

#include <QString>

#include "view_types.h"

class JViewLocator
{
public:
	static bool locate(const QString &explicitPath, const QString &wxidHint, const QString &resultPathHint, JViewLocation *location, QString *errorMessage);
};
