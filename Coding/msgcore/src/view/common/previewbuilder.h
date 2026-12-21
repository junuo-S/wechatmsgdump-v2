#pragma once

#include "view_types.h"

class JPreviewBuilder
{
public:
	static QString build(const JViewMessage &message, int maxLength = 120);
	static QString singleLine(const QString &text);
};
