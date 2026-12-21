#pragma once

#include <QList>
#include <QString>

#include "core_types.h"

class JDatabaseParser;

class JAnalyticsBuilder
{
public:
	static bool build(JDatabaseParser &databaseParser, const JViewAnalyticsRequest &request,
		const QList<JViewConversation> &conversations, JViewAnalyticsReport *report, QString *errorMessage);
};
