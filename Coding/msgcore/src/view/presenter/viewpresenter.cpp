#include "view/presenter/viewpresenter.h"

#include <algorithm>

static QList<JContactCategory> CategoryOrder()
{
	return { JContactCategory::Friend, JContactCategory::Group, JContactCategory::OfficialAccount,
		JContactCategory::Enterprise, JContactCategory::Stranger, JContactCategory::System,
		JContactCategory::Unknown };
}

static QString GroupKey(JContactCategory category, bool hasChatHistory)
{
	return QString::number(static_cast<int>(category)) + (hasChatHistory ? QStringLiteral(":1") : QStringLiteral(":0"));
}

static bool ContainsText(const QString &value, const QString &needle)
{
	return !value.isEmpty() && value.contains(needle, Qt::CaseInsensitive);
}

static bool MatchesQuery(const JViewContact &contact, const QString &needle)
{
	if (needle.isEmpty())
		return true;
	return ContainsText(contact.name, needle) || ContainsText(contact.userName, needle)
	    || ContainsText(contact.remark, needle) || ContainsText(contact.alias, needle);
}

static bool LessByName(const JViewContact &left, const JViewContact &right)
{
	const int compared = QString::compare(left.name, right.name, Qt::CaseInsensitive);
	if (compared != 0)
		return compared < 0;
	return QString::compare(left.userName, right.userName, Qt::CaseInsensitive) < 0;
}

static QString ResolveDisplayName(const JViewPersonInfo &info, const QString &fallbackName)
{
	if (!info.remark.isEmpty())
		return info.remark;
	if (!info.nickName.isEmpty())
		return info.nickName;
	if (!fallbackName.isEmpty())
		return fallbackName;
	if (!info.alias.isEmpty())
		return info.alias;
	return info.userName;
}

QList<JViewContactRow> JViewPresenter::buildContactRows(const QList<JViewContact> &items, const QString &text, qint32 category, const QSet<QString> &groups)
{
	QList<JViewContactRow> rows;
	const QString needle = text.trimmed();
	const QList<JContactCategory> order = CategoryOrder();
	QList<QList<JViewContact>> buckets;
	buckets.resize(order.size() * 2);
	for (const JViewContact &contact : items)
	{
		const int index = order.indexOf(contact.category);
		if (index < 0)
			continue;
		if (category != JViewAllContactCategories && static_cast<std::int32_t>(contact.category) != category)
			continue;
		if (!MatchesQuery(contact, needle))
			continue;
		buckets[index * 2 + (contact.hasChatHistory ? 0 : 1)].append(contact);
	}
	for (int index = 0; index < order.size(); ++index)
	{
		for (int historyIndex = 0; historyIndex < 2; ++historyIndex)
		{
			QList<JViewContact> &matches = buckets[index * 2 + historyIndex];
			if (matches.isEmpty())
				continue;
			std::sort(matches.begin(), matches.end(), LessByName);
			const bool hasChatHistory = historyIndex == 0;
			JViewContactRow header;
			header.header = true;
			header.category = order.at(index);
			header.hasChatHistory = hasChatHistory;
			header.count = static_cast<std::int32_t>(matches.size());
			header.collapsed = groups.contains(GroupKey(header.category, hasChatHistory));
			rows.append(header);
			if (header.collapsed)
				continue;
			for (const JViewContact &contact : matches)
			{
				JViewContactRow row;
				row.category = header.category;
				row.hasChatHistory = hasChatHistory;
				row.contact = contact;
				rows.append(row);
			}
		}
	}
	return rows;
}

QList<JViewContactCategoryStat> JViewPresenter::summarizeContacts(const QList<JViewContact> &contacts)
{
	QList<JViewContactCategoryStat> stats;
	for (const JContactCategory category : CategoryOrder())
	{
		JViewContactCategoryStat stat;
		stat.category = category;
		stats.append(stat);
	}
	for (const JViewContact &contact : contacts)
	{
		for (JViewContactCategoryStat &stat : stats)
		{
			if (stat.category != contact.category)
				continue;
			++stat.total;
			if (contact.hasChatHistory)
				++stat.withChatHistory;
			break;
		}
	}
	return stats;
}

JViewPersonInfo JViewPresenter::describePerson(const QString &user, const JViewContact &contact, const QString &fallbackName, bool isSelf, bool hasHistory)
{
	JViewPersonInfo result;
	result.userName = !contact.userName.isEmpty() ? contact.userName : user;
	result.nickName = contact.name;
	result.remark = contact.remark;
	result.alias = contact.alias;
	result.category = contact.category;
	result.known = !contact.userName.isEmpty();
	result.isSelf = isSelf;
	result.hasChatHistory = hasHistory || contact.hasChatHistory;
	result.displayName = ResolveDisplayName(result, fallbackName);
	return result;
}

QString JViewPresenter::makeGroupKey(JContactCategory category, bool hasChatHistory)
{
	return GroupKey(category, hasChatHistory);
}
