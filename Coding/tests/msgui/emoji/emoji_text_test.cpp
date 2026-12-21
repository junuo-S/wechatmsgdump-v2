#include <QtTest>

#include <QDir>
#include <QFile>
#include <QLibrary>

#include "emoji/emoji_text.h"

namespace
{
QString smile()
{
	return QString::fromUtf8("[\xE5\xBE\xAE\xE7\xAC\x91]");
}
}

class EmojiTextTest : public QObject
{
	Q_OBJECT

private:
	QLibrary m_core;

private slots:
	void initTestCase()
	{
		m_core.setFileName(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("msgcore.dll")));
		QVERIFY(m_core.load());
		QCOMPARE(JEmojiCatalog::instance().size(), 150);
		QVERIFY(JEmojiCatalog::instance().error().isEmpty());
	}

	void catalogLoadsWeChatAssets()
	{
		const JEmojiAsset *asset = JEmojiCatalog::instance().find(smile());
		QVERIFY(asset != nullptr);
		QCOMPARE(asset->id, QStringLiteral("wechat.classic.001"));
		QCOMPARE(asset->asset, QStringLiteral("qrc:/emoji/wechat/classic/001.png"));
		QVERIFY(QFile::exists(QStringLiteral(":/emoji/wechat/classic/001.png")));
	}

	void lookupIsAsciiCaseInsensitive()
	{
		const JEmojiAsset *modern = JEmojiCatalog::instance().find(QStringLiteral("[Blush]"));
		QVERIFY(modern != nullptr);
		QCOMPARE(modern->id, QStringLiteral("wechat.modern.2013"));
		QCOMPARE(JEmojiCatalog::instance().find(QStringLiteral("[bLuSh]"))->id, modern->id);
	}

	void rejectsIncompleteOrUnknownAliases()
	{
		QVERIFY(JEmojiCatalog::instance().find(QStringLiteral("[unknown]")) == nullptr);
		QVERIFY(JEmojiCatalog::instance().find(QStringLiteral("[\xE5\xBE\xAE\xE7\xAC\x91")) == nullptr);
		QVERIFY(JEmojiCatalog::instance().find(QStringLiteral("smile")) == nullptr);
		QVERIFY(JEmojiCatalog::instance().find(QStringLiteral("[]")) == nullptr);
	}

	void preservesRawTextAndSpelling()
	{
		const QString raw = QStringLiteral("\xE5\x89\x8D") + smile()
		    + QString::fromUtf8("\r\n[bLuSh]\xEF\xBC\x81")
		    + QString::fromUtf8("\xE6\x9C\xAA\xE7\x9F\xA5[not-emote]\xE5\x90\x8E");
		const QList<JEmojiSegment> segments = JEmojiText::split(raw);
		QString rebuilt;
		int emojiCount = 0;
		for (const JEmojiSegment &segment : segments)
		{
			rebuilt += segment.text;
			if (segment.isEmoji())
			{
				++emojiCount;
				QVERIFY(!segment.id.isEmpty());
				QVERIFY(segment.asset.startsWith(QStringLiteral("qrc:/")));
				QVERIFY(QFile::exists(QStringLiteral(":/") + segment.asset.mid(5)));
			}
		}
		QCOMPARE(rebuilt, raw);
		QCOMPARE(emojiCount, 2);
		QCOMPARE(segments.at(1).text, smile());
		QCOMPARE(segments.at(3).text, QStringLiteral("[bLuSh]"));
		QCOMPARE(segments.at(3).id, QStringLiteral("wechat.modern.2013"));
		QCOMPARE(segments.last().text, QString::fromUtf8("\xEF\xBC\x81\xE6\x9C\xAA\xE7\x9F\xA5[not-emote]\xE5\x90\x8E"));
	}

	void splitsAdjacentEmojiIndividually()
	{
		const QString raw = QStringLiteral("[Blush]") + smile() + QStringLiteral("[BLUSH]");
		const QList<JEmojiSegment> segments = JEmojiText::split(raw);
		QCOMPARE(segments.size(), 3);
		QVERIFY(segments.at(0).isEmoji());
		QVERIFY(segments.at(1).isEmoji());
		QVERIFY(segments.at(2).isEmoji());
		QCOMPARE(segments.at(0).id, QStringLiteral("wechat.modern.2013"));
		QCOMPARE(segments.at(1).id, QStringLiteral("wechat.classic.001"));
		QCOMPARE(segments.at(2).id, QStringLiteral("wechat.modern.2013"));
	}
};

QTEST_MAIN(EmojiTextTest)
#include "emoji_text_test.moc"
