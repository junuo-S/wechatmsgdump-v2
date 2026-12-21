#pragma once

#include <QList>
#include <QHash>
#include <QString>
#include <QStringView>

// Immutable description of one installed emoji picture.  image is a path
// below the :/emoji resource prefix; asset is the URL handed to Qt Quick.
struct JEmojiAsset
{
	QString id;
	QString image;
	QString asset;
};

// A message is kept as the original plain text.  Segments are a lossless
// partition of that text: concatenating every segment's text yields the input
// byte-for-byte (as QString UTF-16), including the original alias spelling.
struct JEmojiSegment
{
	QString text;
	QString id;
	QString asset;

	bool isEmoji() const { return !id.isEmpty(); }
};

class JEmojiCatalog
{
public:
	static const JEmojiCatalog &instance();

	// Only ASCII letters fold; non-ASCII aliases stay exact.  The returned
	// pointer belongs to the catalog's immutable entry list.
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
	// Recognises complete bracket aliases from the installed catalog and
	// leaves everything else untouched.  Modern aliases win on the seven
	// cross-group collisions; see the generated manifest.
	static QList<JEmojiSegment> split(const QString &text);
};
