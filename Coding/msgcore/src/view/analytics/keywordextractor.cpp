#include "view/analytics/keywordextractor.h"

#include <QSet>
#include <QStringList>
#include <QVector>

#include <algorithm>

static constexpr int gs_minAsciiLength = 2;
static constexpr int gs_maxAsciiLength = 20;
static constexpr int gs_minCjkLength = 2;
static constexpr int gs_maxCjkLength = 4;

static const QSet<QString> &StopWords()
{
	static const QSet<QString> words = {
	    QStringLiteral("the"), QStringLiteral("and"), QStringLiteral("for"), QStringLiteral("you"), QStringLiteral("are"),
	    QStringLiteral("was"), QStringLiteral("not"), QStringLiteral("but"), QStringLiteral("have"), QStringLiteral("this"),
	    QStringLiteral("that"), QStringLiteral("with"), QStringLiteral("from"), QStringLiteral("your"), QStringLiteral("they"),
	    QStringLiteral("will"), QStringLiteral("can"), QStringLiteral("just"), QStringLiteral("now"), QStringLiteral("all"),
	    QStringLiteral("how"), QStringLiteral("why"), QStringLiteral("who"), QStringLiteral("yes"), QStringLiteral("okay"),
	    QStringLiteral("is"), QStringLiteral("of"), QStringLiteral("to"), QStringLiteral("in"), QStringLiteral("on"),
	    QStringLiteral("it"), QStringLiteral("be"), QStringLiteral("as"), QStringLiteral("at"), QStringLiteral("by"),
	    QStringLiteral("or"), QStringLiteral("if"), QStringLiteral("do"), QStringLiteral("my"), QStringLiteral("me"),
	    QStringLiteral("we"), QStringLiteral("us"), QStringLiteral("he"), QStringLiteral("she"), QStringLiteral("his"),
	    QStringLiteral("her"), QStringLiteral("its"), QStringLiteral("our"), QStringLiteral("their"), QStringLiteral("there"),
	    QStringLiteral("here"), QStringLiteral("what"), QStringLiteral("when"), QStringLiteral("where"), QStringLiteral("which"),
	    QStringLiteral("than"), QStringLiteral("then"), QStringLiteral("so"), QStringLiteral("no"), QStringLiteral("up"),
	    QStringLiteral("out"), QStringLiteral("about"), QStringLiteral("into"), QStringLiteral("over"), QStringLiteral("after"),
	    QStringLiteral("before"), QStringLiteral("more"), QStringLiteral("some"), QStringLiteral("any"), QStringLiteral("one"),
	    QStringLiteral("two"), QStringLiteral("get"), QStringLiteral("got"), QStringLiteral("go"), QStringLiteral("going"),
	    QStringLiteral("like"), QStringLiteral("know"), QStringLiteral("think"), QStringLiteral("really"), QStringLiteral("well"),
	    QStringLiteral("oh"), QStringLiteral("hi"), QStringLiteral("thanks"), QStringLiteral("thank"), QStringLiteral("please"),
	    QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("www"), QStringLiteral("com"), QStringLiteral("cn"),
	    QStringLiteral("net"), QStringLiteral("org"), QStringLiteral("html"), QStringLiteral("htm"), QStringLiteral("php"),
	    QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), QStringLiteral("gif"), QStringLiteral("mp4"),
	    QStringLiteral("mp"), QStringLiteral("qq"), QStringLiteral("weixin"), QStringLiteral("wechat"), QStringLiteral("wxid"),
	    QStringLiteral("app"), QStringLiteral("amp"), QStringLiteral("nbsp"), QStringLiteral("span"), QStringLiteral("div"),
	    QStringLiteral("img"), QStringLiteral("src"), QStringLiteral("href"), QStringLiteral("xml"), QStringLiteral("msg"),
	    QStringLiteral("url"), QStringLiteral("id"), QStringLiteral("ok"), QStringLiteral("yeah"),
	    // Pronouns, conjunctions and conversational fillers. Most of these are
	    // split out by SeparatorChars before n-grams are counted; the rest are
	    // filtered here after extraction.
	    QStringLiteral("我们"), QStringLiteral("你们"), QStringLiteral("他们"), QStringLiteral("她们"), QStringLiteral("它们"),
	    QStringLiteral("咱们"), QStringLiteral("大家"), QStringLiteral("自己"), QStringLiteral("别人"), QStringLiteral("人家"),
	    QStringLiteral("这个"), QStringLiteral("那个"), QStringLiteral("这些"), QStringLiteral("那些"), QStringLiteral("这样"),
	    QStringLiteral("那样"), QStringLiteral("这里"), QStringLiteral("那里"), QStringLiteral("什么"), QStringLiteral("怎么"),
	    QStringLiteral("怎么样"), QStringLiteral("怎么办"), QStringLiteral("为什么"), QStringLiteral("哪里"), QStringLiteral("哪个"),
	    QStringLiteral("就是"), QStringLiteral("还是"), QStringLiteral("但是"), QStringLiteral("可是"), QStringLiteral("不过"),
	    QStringLiteral("然后"), QStringLiteral("因为"), QStringLiteral("所以"), QStringLiteral("如果"), QStringLiteral("虽然"),
	    QStringLiteral("而且"), QStringLiteral("或者"), QStringLiteral("以及"), QStringLiteral("还有"), QStringLiteral("另外"),
	    QStringLiteral("其实"), QStringLiteral("当然"), QStringLiteral("确实"), QStringLiteral("真的"), QStringLiteral("已经"),
	    QStringLiteral("正在"), QStringLiteral("曾经"), QStringLiteral("一直"), QStringLiteral("总是"), QStringLiteral("老是"),
	    QStringLiteral("从来"), QStringLiteral("没有"), QStringLiteral("不是"), QStringLiteral("不能"), QStringLiteral("不会"),
	    QStringLiteral("不要"), QStringLiteral("不用"), QStringLiteral("可以"), QStringLiteral("可能"), QStringLiteral("应该"),
	    QStringLiteral("需要"), QStringLiteral("必须"), QStringLiteral("也许"), QStringLiteral("大概"), QStringLiteral("好像"),
	    QStringLiteral("似乎"), QStringLiteral("比较"), QStringLiteral("非常"), QStringLiteral("特别"), QStringLiteral("十分"),
	    QStringLiteral("有点"), QStringLiteral("一点"), QStringLiteral("一些"), QStringLiteral("一下"), QStringLiteral("一样"),
	    QStringLiteral("一起"), QStringLiteral("一边"), QStringLiteral("一直"), QStringLiteral("一般"), QStringLiteral("一定"),
	    QStringLiteral("一旦"), QStringLiteral("一切"), QStringLiteral("无论"), QStringLiteral("不管"), QStringLiteral("只要"),
	    QStringLiteral("只有"), QStringLiteral("除了"), QStringLiteral("关于"), QStringLiteral("对于"), QStringLiteral("至于"),
	    QStringLiteral("由于"), QStringLiteral("为了"), QStringLiteral("通过"), QStringLiteral("按照"), QStringLiteral("根据"),
	    QStringLiteral("随着"), QStringLiteral("直到"), QStringLiteral("等等"), QStringLiteral("之类"), QStringLiteral("什么的"),
	    QStringLiteral("的话"), QStringLiteral("来说"), QStringLiteral("来看"), QStringLiteral("起来"), QStringLiteral("出来"),
	    QStringLiteral("下去"), QStringLiteral("上去"), QStringLiteral("过来"), QStringLiteral("过去"), QStringLiteral("回来"),
	    QStringLiteral("回去"), QStringLiteral("进来"), QStringLiteral("进去"), QStringLiteral("上来"), QStringLiteral("下来"),
	    QStringLiteral("看来"), QStringLiteral("想想"), QStringLiteral("看看"), QStringLiteral("说说"), QStringLiteral("试试"),
	    QStringLiteral("问问"), QStringLiteral("找找"), QStringLiteral("你好"), QStringLiteral("您好"), QStringLiteral("好的"),
	    QStringLiteral("好吧"), QStringLiteral("行吧"), QStringLiteral("对吧"), QStringLiteral("是啊"), QStringLiteral("嗯嗯"),
	    QStringLiteral("哦哦"), QStringLiteral("哈哈"), QStringLiteral("哈哈哈"), QStringLiteral("呵呵"), QStringLiteral("嘿嘿"),
	    QStringLiteral("嘻嘻"), QStringLiteral("谢谢"), QStringLiteral("谢谢你"), QStringLiteral("感谢"), QStringLiteral("麻烦"),
	    QStringLiteral("麻烦你"), QStringLiteral("不好意思"), QStringLiteral("对不起"), QStringLiteral("没关系"), QStringLiteral("没问题"),
	    QStringLiteral("不客气"), QStringLiteral("稍等"), QStringLiteral("等一下"), QStringLiteral("在吗"), QStringLiteral("在不在"),
	    QStringLiteral("收到"), QStringLiteral("明白"), QStringLiteral("明白了"), QStringLiteral("知道了"), QStringLiteral("好的好的"),
	    QStringLiteral("辛苦了"), QStringLiteral("早安"), QStringLiteral("晚安"), QStringLiteral("拜拜"), QStringLiteral("再见"),
	    QStringLiteral("回头见"), QStringLiteral("明天见"), QStringLiteral("今天"), QStringLiteral("明天"), QStringLiteral("昨天"),
	    QStringLiteral("现在"), QStringLiteral("刚才"), QStringLiteral("以前"), QStringLiteral("以后"), QStringLiteral("最近"),
	    QStringLiteral("时候"), QStringLiteral("时间"), QStringLiteral("今年"), QStringLiteral("去年"), QStringLiteral("明年"),
	    QStringLiteral("上午"), QStringLiteral("下午"), QStringLiteral("晚上"), QStringLiteral("早上"), QStringLiteral("中午"),
	    QStringLiteral("凌晨"), QStringLiteral("周一"), QStringLiteral("周二"), QStringLiteral("周三"), QStringLiteral("周四"),
	    QStringLiteral("周五"), QStringLiteral("周六"), QStringLiteral("周日"), QStringLiteral("周末"), QStringLiteral("星期"),
	    QStringLiteral("每天"), QStringLiteral("每晚"), QStringLiteral("每次"), QStringLiteral("每年"), QStringLiteral("每月"),
	    QStringLiteral("东西"), QStringLiteral("事情"), QStringLiteral("问题"), QStringLiteral("情况"), QStringLiteral("地方"),
	    QStringLiteral("方面"), QStringLiteral("样子"), QStringLiteral("意思"), QStringLiteral("办法"), QStringLiteral("方法"),
	    QStringLiteral("原因"), QStringLiteral("结果"), QStringLiteral("开始"), QStringLiteral("结束"), QStringLiteral("后来"),
	    QStringLiteral("之前"), QStringLiteral("之后"), QStringLiteral("里面"), QStringLiteral("外面"), QStringLiteral("上面"),
	    QStringLiteral("下面"), QStringLiteral("前面"), QStringLiteral("后面"), QStringLiteral("中间"), QStringLiteral("旁边"),
	    QStringLiteral("附近"), QStringLiteral("左右"), QStringLiteral("部分"), QStringLiteral("消息"), QStringLiteral("信息"),
	    QStringLiteral("微信"), QStringLiteral("电话"), QStringLiteral("手机"), QStringLiteral("视频"), QStringLiteral("语音"),
	    QStringLiteral("图片"), QStringLiteral("截图"), QStringLiteral("文件"), QStringLiteral("链接"), QStringLiteral("聊天"),
	    QStringLiteral("说话"), QStringLiteral("讲话"), QStringLiteral("回复"), QStringLiteral("知道"), QStringLiteral("不知道"),
	    QStringLiteral("觉得"), QStringLiteral("感觉"), QStringLiteral("认为"), QStringLiteral("希望"), QStringLiteral("想要"),
	    QStringLiteral("准备"), QStringLiteral("继续"), QStringLiteral("进行"), QStringLiteral("出现"), QStringLiteral("发生"),
	    QStringLiteral("成为"), QStringLiteral("作为"), QStringLiteral("使用"), QStringLiteral("利用"), QStringLiteral("得到"),
	    QStringLiteral("找到"), QStringLiteral("看到"), QStringLiteral("听到"), QStringLiteral("说到"), QStringLiteral("想到"),
	    QStringLiteral("做到"), QStringLiteral("拿到"), QStringLiteral("遇到"), QStringLiteral("发现"), QStringLiteral("表示"),
	    QStringLiteral("告诉"), QStringLiteral("回答"), QStringLiteral("帮忙"), QStringLiteral("帮我"), QStringLiteral("发我"),
	    QStringLiteral("发一下"), QStringLiteral("看一下"), QStringLiteral("帮我看"), QStringLiteral("发给"), QStringLiteral("交给"),
	    QStringLiteral("送给"), QStringLiteral("好好"), QStringLiteral("第一"), QStringLiteral("第二"), QStringLiteral("第三"),
	    QStringLiteral("很多"), QStringLiteral("不少"), QStringLiteral("好多"), QStringLiteral("太多"), QStringLiteral("很好"),
	    QStringLiteral("太好"), QStringLiteral("更好"), QStringLiteral("最好"), QStringLiteral("更多"), QStringLiteral("最大"),
	    QStringLiteral("还好"), QStringLiteral("还行"), QStringLiteral("还早"), QStringLiteral("还想"), QStringLiteral("还喜欢"),
	    QStringLiteral("还差")};
	return words;
}

static const QSet<QChar> &FunctionChars()
{
	static const QSet<QChar> chars = [] {
		QSet<QChar> result;
		const QString literal = QStringLiteral(
		    "的了是在有就不也都这那啊吧呢哦嗯过我和你他她吗嘛啦呀哈呗么什怎哪谁没能会要可以所为于被把让给到从对跟向与及或而但却还又再很太更最着得地之其此些个各每自己咱它们该若则因且并等用来去上下里外中前后间面一您");
		for (const QChar character : literal)
			result.insert(character);
		return result;
	}();
	return chars;
}

// Characters that almost always separate content phrases in chat messages.
// Splitting on them prevents fragments such as "起去吃饭" from being counted
// as one longer keyword. The wider FunctionChars set above is still used to
// reject tokens made mostly of grammatical characters.
static const QSet<QChar> &SeparatorChars()
{
	static const QSet<QChar> chars = [] {
		QSet<QChar> result;
		const QString literal = QStringLiteral(
		    "的了是在有就不也都这那啊吧呢哦嗯过我和你他她吗嘛啦呀哈呗么什怎哪谁没被把让给到从对于而但却之其此些个各每咱它们该若则因且或很最又再着来去您");
		for (const QChar character : literal)
			result.insert(character);
		return result;
	}();
	return chars;
}

// Conversational openers like "今天" or "感觉" often sit next to a real topic.
// Strip them from the front of a run when at least two content characters
// remain, so "今天天气" contributes "天气" instead of a date phrase.
static const QStringList &LeadingNoiseWords()
{
	static const QStringList words = {
	    QStringLiteral("今天"), QStringLiteral("明天"), QStringLiteral("昨天"), QStringLiteral("上午"), QStringLiteral("下午"),
	    QStringLiteral("晚上"), QStringLiteral("早上"), QStringLiteral("中午"), QStringLiteral("今年"), QStringLiteral("明年"),
	    QStringLiteral("刚才"), QStringLiteral("其实"), QStringLiteral("然后"), QStringLiteral("所以"), QStringLiteral("但是"),
	    QStringLiteral("因为"), QStringLiteral("如果"), QStringLiteral("虽然"), QStringLiteral("而且"), QStringLiteral("或者"),
	    QStringLiteral("不过"), QStringLiteral("可是"), QStringLiteral("感觉"), QStringLiteral("知道"), QStringLiteral("觉得"),
	    QStringLiteral("认为"), QStringLiteral("希望"), QStringLiteral("准备"), QStringLiteral("想要"), QStringLiteral("开始"),
	    QStringLiteral("继续")};
	return words;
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

static bool IsFunctionHeavy(const QString &token)
{
	int contentCount = 0;
	for (const QChar character : token)
	{
		if (!FunctionChars().contains(character))
			++contentCount;
	}
	if (token.size() <= 2)
		return contentCount == 0;
	return contentCount < 2;
}

static QString StripLeadingNoise(QString token)
{
	bool changed = true;
	while (changed)
	{
		changed = false;
		for (const QString &word : LeadingNoiseWords())
		{
			if (token.size() >= word.size() + 2 && token.startsWith(word))
			{
				token.remove(0, word.size());
				changed = true;
				break;
			}
		}
	}
	return token;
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
			addToken(ascii, false);
		ascii.clear();
	};
	const auto flushCjk = [this, &cjk]() {
		const QString content = StripLeadingNoise(cjk);
		cjk.clear();
		if (content.size() < gs_minCjkLength)
			return;
		for (int length = gs_maxCjkLength; length >= gs_minCjkLength; --length)
		{
			for (int index = 0; index + length <= content.size(); ++index)
				addToken(content.mid(index, length), true);
		}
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
		{
			if (SeparatorChars().contains(character))
				flushCjk();
			else
				cjk.append(character);
		}
		else
			flushCjk();
	}
	flushAscii();
	flushCjk();
}

void JKeywordExtractor::addToken(const QString &token, bool cjk)
{
	if (token.isEmpty() || StopWords().contains(token) || IsFunctionHeavy(token))
		return;
	QHash<QString, std::int64_t> *bucket = &m_asciiCounts;
	if (cjk)
	{
		if (token.size() == 2)
			bucket = &m_cjkCounts2;
		else if (token.size() == 3)
			bucket = &m_cjkCounts3;
		else if (token.size() == 4)
			bucket = &m_cjkCounts4;
		else
			return;
	}
	const auto iterator = bucket->find(token);
	if (iterator != bucket->end())
	{
		++iterator.value();
		return;
	}
	// Keep separate quotas for every token length. A single shared table fills
	// up with short n-grams first, which made every keyword look like a
	// two-character fragment.
	const std::size_t bucketLimit = std::max<std::size_t>(1, m_maxKeys / 4);
	if (static_cast<std::size_t>(bucket->size()) >= bucketLimit)
	{
		m_truncated = true;
		return;
	}
	bucket->insert(token, 1);
}

QList<JViewAnalyticsKeyword> JKeywordExtractor::top(std::uint32_t limit) const
{
	QList<JViewAnalyticsKeyword> result;
	if (limit == 0)
		return result;

	QHash<QString, std::int64_t> counts;
	const auto mergeCounts = [&counts](const QHash<QString, std::int64_t> &source) {
		for (auto iterator = source.constBegin(); iterator != source.constEnd(); ++iterator)
			counts.insert(iterator.key(), iterator.value());
	};
	mergeCounts(m_asciiCounts);
	mergeCounts(m_cjkCounts2);
	mergeCounts(m_cjkCounts3);
	mergeCounts(m_cjkCounts4);
	if (counts.isEmpty())
		return result;

	// A short CJK fragment is dropped when a longer token containing it occurs
	// almost as often. This keeps "生日快乐" instead of its two-character
	// pieces, while a genuine short word that also appears on its own remains.
	QHash<QString, std::int64_t> coveredByLonger;
	for (auto iterator = counts.constBegin(); iterator != counts.constEnd(); ++iterator)
	{
		const QString &token = iterator.key();
		if (token.size() < 3 || token.size() > gs_maxCjkLength || !IsCjkToken(token))
			continue;
		for (int length = gs_minCjkLength; length < token.size(); ++length)
		{
			for (int index = 0; index + length <= token.size(); ++index)
			{
				const QString fragment = token.mid(index, length);
				if (iterator.value() > coveredByLonger.value(fragment))
					coveredByLonger.insert(fragment, iterator.value());
			}
		}
	}

	QVector<QPair<QString, std::int64_t>> entries;
	entries.reserve(counts.size());
	for (auto iterator = counts.constBegin(); iterator != counts.constEnd(); ++iterator)
	{
		const QString &token = iterator.key();
		if (token.size() >= gs_minCjkLength && token.size() < gs_maxCjkLength && IsCjkToken(token))
		{
			const std::int64_t longerCount = coveredByLonger.value(token, 0);
			if (longerCount > 0 && longerCount * 5 >= iterator.value() * 4)
				continue;
		}
		entries.append(qMakePair(token, iterator.value()));
	}
	const auto ordered = [](const QPair<QString, std::int64_t> &left, const QPair<QString, std::int64_t> &right) {
		if (left.second != right.second)
			return left.second > right.second;
		if (left.first.size() != right.first.size())
			return left.first.size() > right.first.size();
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
