#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringView>

#include "emoji/emoji_types.h"

class JEmojiCatalog
{
public:
	static const JEmojiCatalog &instance();

	const JEmojiAsset *find(QStringView token) const;
	int size() const { return static_cast<int>(m_entries.size()); }
	QString error() const { return m_error; }

private:
	JEmojiCatalog();

	struct AliasValue
	{
		int index = -1;
		int priority = -1;
	};

	QList<JEmojiAsset> m_entries;
	QHash<QString, AliasValue> m_aliases;
	QString m_error;
};

class JEmojiText
{
public:
	static QList<JEmojiSegment> split(const QString &text);
};
