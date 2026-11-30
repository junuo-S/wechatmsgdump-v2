#pragma once

#include <QHash>
#include <QString>

#include "view_types.h"

class JNameDirectory
{
public:
	void setContacts(const QHash<QString, JViewContact> &contacts);
	QString displayName(const QString &userName, const QString &fallback = QString()) const;
	const QHash<QString, JViewContact> &contacts() const;
	static QString builtinName(const QString &userName);

private:
	QHash<QString, JViewContact> m_contacts;
};
