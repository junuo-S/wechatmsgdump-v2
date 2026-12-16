#include "view/analytics/keywordextractor.h"

#include <QSet>
#include <QStringList>
#include <QVector>

#include <algorithm>

static constexpr int gs_minAsciiLength = 2;
static constexpr int gs_maxAsciiLength = 20;

static const QSet<QString> &StopWords()
{
	static const QSet<QString> words = {
	    QStringLiteral("the"), QStringLiteral("and"), QStringLiteral("for"), QStringLiteral("you"), QStringLiteral("are"),
	    QStringLiteral("was"), QStringLiteral("not"), QStringLiteral("but"), QStringLiteral("have"), QStringLiteral("this"),
	    QStringLiteral("that"), QStringLiteral("with"), QStringLiteral("from"), QStringLiteral("your"), QStringLiteral("they"),
	    QStringLiteral("will"), QStringLiteral("can"), QStringLiteral("just"), QStringLiteral("now"), QStringLiteral("all"),
	    QStringLiteral("how"), QStringLiteral("why"), QStringLiteral("who"), QStringLiteral("yes"), QStringLiteral("okay"),
	    QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("www"), QStringLiteral("com"), QStringLiteral("cn"),
	    QStringLiteral("net"), QStringLiteral("org"), QStringLiteral("html"), QStringLiteral("htm"), QStringLiteral("php"),
	    QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), QStringLiteral("gif"), QStringLiteral("mp4"),
	    QStringLiteral("mp"), QStringLiteral("qq"), QStringLiteral("weixin"), QStringLiteral("wechat"), QStringLiteral("wxid"),
	    QStringLiteral("app"), QStringLiteral("amp"), QStringLiteral("nbsp"), QStringLiteral("span"), QStringLiteral("div"),
	    QStringLiteral("img"), QStringLiteral("src"), QStringLiteral("href"), QStringLiteral("xml"), QStringLiteral("msg"),
	    QStringLiteral("url"), QStringLiteral("id"), QStringLiteral("ok"), QStringLiteral("yeah"),
	    QStringLiteral("我们"), QStringLiteral("你们"), QStringLiteral("他们"), QStringLiteral("什么"), QStringLiteral("就是"),
	    QStringLiteral("这个"), QStringLiteral("那个"), QStringLiteral("可以"), QStringLiteral("没有"), QStringLiteral("不是"),
	    QStringLiteral("还是"), QStringLiteral("一个"), QStringLiteral("自己"), QStringLiteral("现在"), QStringLiteral("真的"),
	    QStringLiteral("已经"), QStringLiteral("知道"), QStringLiteral("觉得"), QStringLiteral("然后"), QStringLiteral("因为")};
	return words;
}

static const QSet<QChar> &FunctionChars()
{
	static const QSet<QChar> chars = {
	    QChar(0x7684), QChar(0x4E86), QChar(0x662F), QChar(0x5728), QChar(0x6709), QChar(0x5C31), QChar(0x4E0D),
	    QChar(0x4E5F), QChar(0x90FD), QChar(0x8FD9), QChar(0x90A3), QChar(0x554A), QChar(0x5427), QChar(0x5462),
	    QChar(0x54E6), QChar(0x55EF), QChar(0x8FC7), QChar(0x6211), QChar(0x4F60), QChar(0x4ED6), QChar(0x5979), QChar(0x548C)};
	return chars;
}

static bool IsAsciiWordChar(QChar character)
{
	const char16_t code = character.unicode();
	return (code >= QLatin1Char('0').unicode() && code <= QLatin1Char('9').unicode()) ||
	       (code >= QLatin1Char('a').unicode() && code <= QLatin1Char('z').unicode()) ||
	       (code >= QLatin1Char('A').unicode() && code <= QLatin1Char('Z').unicode()) || code == QLatin1Char('_').unicode();
}

static bool IsCjkChar(QChar character)
{
	if (character.unicode() < 0x2E80)
		return false;
	return character.isLetter() || character.isMark();
}

static bool IsDigitsOnly(const QString &token)
{
	for (const QChar character : token)
	{
		if (!character.isDigit())
			return false;
	}
	return true;
}

static bool IsCjkToken(const QString &token)
{
	for (const QChar character : token)
	{
		if (!IsCjkChar(character))
			return false;
	}
	return !token.isEmpty();
}

static bool IsFunctionOnly(const QString &token)
{
	for (const QChar character : token)
	{
		if (!FunctionChars().contains(character))
			return false;
	}
	return true;
}

JKeywordExtractor::JKeywordExtractor(std::size_t maxKeys)
	: m_maxKeys(maxKeys == 0 ? 20000 : maxKeys)
{
}

void JKeywordExtractor::feed(const QString &text)
{
	m_chars += text.size();
	QString ascii;
	QString cjk;
	const auto flushAscii = [this, &ascii]() {
		if (ascii.size() >= gs_minAsciiLength && ascii.size() <= gs_maxAsciiLength && !IsDigitsOnly(ascii))
			addToken(ascii);
		ascii.clear();
	};
	const auto flushCjk = [this, &cjk]() {
		for (int index = 0; index + 2 <= cjk.size(); ++index)
			addToken(cjk.mid(index, 2));
		for (int index = 0; index + 3 <= cjk.size(); ++index)
			addToken(cjk.mid(index, 3));
		cjk.clear();
	};
	for (const QChar character : text)
	{
		if (IsAsciiWordChar(character))
		{
			flushCjk();
			ascii.append(character.toLower());
			continue;
		}
		flushAscii();
		if (IsCjkChar(character))
			cjk.append(character);
		else
			flushCjk();
	}
	flushAscii();
	flushCjk();
}

void JKeywordExtractor::addToken(const QString &token)
{
	if (token.isEmpty() || StopWords().contains(token) || IsFunctionOnly(token))
		return;
	const auto iterator = m_counts.find(token);
	if (iterator != m_counts.end())
	{
		++iterator.value();
		return;
	}
	if (static_cast<std::size_t>(m_counts.size()) >= m_maxKeys)
	{
		m_truncated = true;
		return;
	}
	m_counts.insert(token, 1);
}

QList<JViewAnalyticsKeyword> JKeywordExtractor::top(std::uint32_t limit) const
{
	QList<JViewAnalyticsKeyword> result;
	if (limit == 0 || m_counts.isEmpty())
		return result;

	QHash<QString, std::int64_t> coveredByTriple;
	for (auto iterator = m_counts.constBegin(); iterator != m_counts.constEnd(); ++iterator)
	{
		const QString &token = iterator.key();
		if (token.size() != 3 || !IsCjkToken(token))
			continue;
		for (int index = 0; index + 2 <= 3; ++index)
		{
			const QString pair = token.mid(index, 2);
			if (iterator.value() > coveredByTriple.value(pair))
				coveredByTriple.insert(pair, iterator.value());
		}
	}

	QVector<QPair<QString, std::int64_t>> entries;
	entries.reserve(m_counts.size());
	for (auto iterator = m_counts.constBegin(); iterator != m_counts.constEnd(); ++iterator)
	{
		const QString &token = iterator.key();
		if (token.size() == 2 && IsCjkToken(token))
		{
			const std::int64_t tripleCount = coveredByTriple.value(token, 0);
			if (tripleCount > 0 && iterator.value() * 20 <= tripleCount * 21)
				continue;
		}
		entries.append(qMakePair(token, iterator.value()));
	}
	const auto ordered = [](const QPair<QString, std::int64_t> &left, const QPair<QString, std::int64_t> &right) {
		if (left.second != right.second)
			return left.second > right.second;
		return left.first < right.first;
	};
	std::partial_sort(entries.begin(), entries.begin() + std::min<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(limit), entries.size()),
		entries.end(), ordered);
	const int count = std::min<int>(static_cast<int>(limit), entries.size());
	result.reserve(count);
	for (int index = 0; index < count; ++index)
	{
		JViewAnalyticsKeyword keyword;
		keyword.word = entries.at(index).first;
		keyword.count = entries.at(index).second;
		result.append(keyword);
	}
	return result;
}

std::int64_t JKeywordExtractor::chars() const
{
	return m_chars;
}

bool JKeywordExtractor::truncated() const
{
	return m_truncated;
}
