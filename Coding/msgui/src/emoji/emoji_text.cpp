#include "emoji_text.h"

#include <QByteArray>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QVector>

#include <utility>

namespace
{

constexpr auto CatalogPath = ":/emoji/wechat.json";
constexpr auto ResourcePrefix = ":/emoji/";
constexpr auto AssetUrlPrefix = "qrc:/emoji/";

QString foldAscii(QStringView text)
{
	QString result;
	result.reserve(text.size());
	for (const QChar character : text)
	{
		const ushort value = character.unicode();
		result.append(value >= 'A' && value <= 'Z' ? QChar(value + ('a' - 'A')) : character);
	}
	return result;
}

bool validImagePath(const QString &image)
{
	return image.startsWith(QStringLiteral("wechat/")) && !image.contains(QStringLiteral("..")) &&
		image.endsWith(QStringLiteral(".png")) && QFile::exists(QString(ResourcePrefix) + image);
}

} // namespace

JEmojiCatalog::JEmojiCatalog()
{
	QFile file(QString::fromLatin1(CatalogPath));
	if (!file.open(QIODevice::ReadOnly))
	{
		m_error = QStringLiteral("cannot open %1").arg(QString::fromLatin1(CatalogPath));
		return;
	}
	QJsonParseError parseError;
	const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
	if (parseError.error != QJsonParseError::NoError || !document.isObject())
	{
		m_error = QStringLiteral("invalid emoji catalog: %1").arg(parseError.errorString());
		return;
	}
	const QJsonArray records = document.object().value(QStringLiteral("emojis")).toArray();
	if (records.isEmpty())
	{
		m_error = QStringLiteral("emoji catalog has no records");
		return;
	}

	struct PendingAliases
	{
		int index = -1;
		int priority = 0;
		QStringList aliases;
	};
	QVector<PendingAliases> pending;
	pending.reserve(records.size());

	for (const QJsonValue &value : records)
	{
		const QJsonObject record = value.toObject();
		const QString id = record.value(QStringLiteral("id")).toString();
		const QString image = record.value(QStringLiteral("image")).toString();
		const int priority = record.value(QStringLiteral("priority")).toInt(-1);
		const QJsonObject aliasObject = record.value(QStringLiteral("aliases")).toObject();
		if (id.isEmpty() || priority < 0 || !validImagePath(image) || aliasObject.isEmpty())
		{
			m_error = QStringLiteral("invalid emoji record");
			m_entries.clear();
			m_aliases.clear();
			return;
		}

		PendingAliases aliases;
		aliases.index = static_cast<int>(m_entries.size());
		aliases.priority = priority;
		for (auto language = aliasObject.constBegin(); language != aliasObject.constEnd(); ++language)
		{
			const QJsonArray tokens = language.value().toArray();
			for (const QJsonValue &tokenValue : tokens)
			{
				const QString token = tokenValue.toString();
				if (token.size() < 3 || !token.startsWith(QLatin1Char('[')) || !token.endsWith(QLatin1Char(']')))
				{
					m_error = QStringLiteral("emoji %1 has an invalid alias").arg(id);
					m_entries.clear();
					m_aliases.clear();
					return;
				}
				aliases.aliases.append(token);
			}
		}
		if (aliases.aliases.isEmpty())
		{
			m_error = QStringLiteral("emoji %1 has no aliases").arg(id);
			m_entries.clear();
			m_aliases.clear();
			return;
		}
		m_entries.append(JEmojiAsset{id, image, QString::fromLatin1(AssetUrlPrefix) + image});
		pending.append(std::move(aliases));
	}

	// Resolve only after m_entries is complete: pointers are never stored in
	// the map and a reallocation cannot invalidate an alias target.
	for (const PendingAliases &record : pending)
	{
		for (const QString &token : record.aliases)
		{
			const QString key = foldAscii(token);
			auto existing = m_aliases.find(key);
			if (existing == m_aliases.end() || record.priority > existing->priority)
				m_aliases.insert(key, AliasValue{record.index, record.priority});
		}
	}
}

const JEmojiCatalog &JEmojiCatalog::instance()
{
	static const JEmojiCatalog catalog;
	return catalog;
}

const JEmojiAsset *JEmojiCatalog::find(QStringView token) const
{
	const auto found = m_aliases.constFind(foldAscii(token));
	if (found == m_aliases.constEnd())
		return nullptr;
	return &m_entries.at(found->index);
}

QList<JEmojiSegment> JEmojiText::split(const QString &text)
{
	QList<JEmojiSegment> segments;
	if (text.isEmpty())
		return segments;

	const JEmojiCatalog &catalog = JEmojiCatalog::instance();
	qsizetype plainStart = 0;
	qsizetype index = 0;
	while (index < text.size())
	{
		if (text.at(index) != QLatin1Char('[') || catalog.size() == 0)
		{
			++index;
			continue;
		}
		const qsizetype close = text.indexOf(QLatin1Char(']'), index + 1);
		if (close < 0)
			break;
		const QStringView token = QStringView(text).mid(index, close - index + 1);
		const JEmojiAsset *asset = catalog.find(token);
		if (asset == nullptr)
		{
			++index;
			continue;
		}
		if (index > plainStart)
		{
			JEmojiSegment plain;
			plain.text = text.mid(plainStart, index - plainStart);
			segments.append(std::move(plain));
		}
		JEmojiSegment emoji;
		emoji.text = token.toString();
		emoji.id = asset->id;
		emoji.asset = asset->asset;
		segments.append(std::move(emoji));
		index = close + 1;
		plainStart = index;
	}
	if (plainStart < text.size())
	{
		JEmojiSegment plain;
		plain.text = text.mid(plainStart);
		segments.append(std::move(plain));
	}
	return segments;
}
