#pragma once

#include <QList>
#include <QSet>
#include <QString>

#include <algorithm>
#include <cstdint>

#include "view_types.h"

namespace JContactGroupingDetail
{
inline bool containsText(const QString &value, const QString &needle)
{
	return !value.isEmpty() && value.contains(needle, Qt::CaseInsensitive);
}

inline bool matchesQuery(const JViewContact &contact, const QString &needle)
{
	if (needle.isEmpty())
		return true;
	return containsText(contact.name, needle) || containsText(contact.userName, needle)
	    || containsText(contact.remark, needle) || containsText(contact.alias, needle);
}

inline bool lessByName(const JViewContact &left, const JViewContact &right)
{
	const int compared = QString::compare(left.name, right.name, Qt::CaseInsensitive);
	if (compared != 0)
		return compared < 0;
	return QString::compare(left.userName, right.userName, Qt::CaseInsensitive) < 0;
}
}

class JContactGrouping
{
public:
	static constexpr std::int32_t allCategories = -1;

	static QList<JContactCategory> categoryOrder()
	{
		return { JContactCategory::Friend, JContactCategory::Group, JContactCategory::OfficialAccount,
			JContactCategory::Enterprise, JContactCategory::Stranger, JContactCategory::System,
			JContactCategory::Unknown };
	}

	static QString groupKey(JContactCategory category, bool hasChatHistory)
	{
		return QString::number(static_cast<int>(category))
		    + (hasChatHistory ? QStringLiteral(":1") : QStringLiteral(":0"));
	}

	static bool buildRows(const QList<JViewContact> &contacts, const QString &query, std::int32_t categoryFilter,
		const QSet<QString> &collapsedGroups, QList<JViewContactRow> *rows)
	{
		if (rows == nullptr)
			return false;
		rows->clear();
		const QString needle = query.trimmed();
		const QList<JContactCategory> order = categoryOrder();
		QList<QList<JViewContact>> buckets;
		buckets.resize(order.size() * 2);
		for (const JViewContact &contact : contacts)
		{
			const int index = order.indexOf(contact.category);
			if (index < 0)
				continue;
			if (categoryFilter != allCategories && static_cast<std::int32_t>(contact.category) != categoryFilter)
				continue;
			if (!JContactGroupingDetail::matchesQuery(contact, needle))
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
				std::sort(matches.begin(), matches.end(), JContactGroupingDetail::lessByName);
				const bool hasChatHistory = historyIndex == 0;
				JViewContactRow header;
				header.header = true;
				header.category = order.at(index);
				header.hasChatHistory = hasChatHistory;
				header.count = static_cast<std::int32_t>(matches.size());
				header.collapsed = collapsedGroups.contains(groupKey(header.category, hasChatHistory));
				rows->append(header);
				if (header.collapsed)
					continue;
				for (const JViewContact &contact : matches)
				{
					JViewContactRow row;
					row.category = header.category;
					row.hasChatHistory = hasChatHistory;
					row.contact = contact;
					rows->append(row);
				}
			}
		}
		return true;
	}

	static void summarize(const QList<JViewContact> &contacts, QList<JViewContactCategoryStat> *stats)
	{
		if (stats == nullptr)
			return;
		stats->clear();
		for (const JContactCategory category : categoryOrder())
		{
			JViewContactCategoryStat stat;
			stat.category = category;
			stats->append(stat);
		}
		for (const JViewContact &contact : contacts)
		{
			for (JViewContactCategoryStat &stat : *stats)
			{
				if (stat.category != contact.category)
					continue;
				++stat.total;
				if (contact.hasChatHistory)
					++stat.withChatHistory;
				break;
			}
		}
	}
};
