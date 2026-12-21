#pragma once

#include "base/com_base.h"
#include "core_interface.h"

class JViewPresenter : public IJViewPresenter
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJViewPresenter)
	END_INTERFACE_MAP()

	QList<JViewContactRow> buildContactRows(const QList<JViewContact> &items, const QString &text, std::int32_t category, const QSet<QString> &groups) override;
	QList<JViewContactCategoryStat> summarizeContacts(const QList<JViewContact> &contacts) override;
	JViewPersonInfo describePerson(const QString &user, const JViewContact &contact, const QString &fallbackName, bool isSelf, bool hasHistory) override;
	QString makeGroupKey(JContactCategory category, bool hasChatHistory) override;
};
