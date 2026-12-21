#include "viewer_controller.h"

#include "avatar_image_provider.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <exception>

#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("msgui.viewer");

static QString singleLine(const QString &text)
{
	QString result = text;
	result.replace(QLatin1Char('\r'), QLatin1Char(' '));
	result.replace(QLatin1Char('\n'), QLatin1Char(' '));
	result.replace(QLatin1Char('\t'), QLatin1Char(' '));
	return result;
}

static QVariantList emojiSegmentsToVariant(const QList<JEmojiSegment> &segments)
{
	QVariantList result;
	result.reserve(segments.size());
	for (const JEmojiSegment &segment : segments)
	{
		QVariantMap item;
		if (segment.isEmoji())
		{
			item.insert(QStringLiteral("kind"), QStringLiteral("emoji"));
			item.insert(QStringLiteral("id"), segment.id);
			item.insert(QStringLiteral("asset"), segment.asset);
		}
		else
		{
			item.insert(QStringLiteral("kind"), QStringLiteral("text"));
		}
		item.insert(QStringLiteral("text"), segment.text);
		result.append(item);
	}
	return result;
}

static QVariantMap contentToVariant(const JViewContent &content)
{
	QVariantMap map;
	map.insert(QStringLiteral("text"), content.text);
	map.insert(QStringLiteral("textSegments"), emojiSegmentsToVariant(content.textSegments));
	map.insert(QStringLiteral("title"), content.title);
	map.insert(QStringLiteral("description"), content.description);
	map.insert(QStringLiteral("url"), content.url);
	map.insert(QStringLiteral("sourceName"), content.sourceName);
	map.insert(QStringLiteral("fileName"), content.fileName);
	map.insert(QStringLiteral("fileExt"), content.fileExt);
	map.insert(QStringLiteral("quoteSender"), content.quoteSender);
	map.insert(QStringLiteral("quoteText"), content.quoteText);
	map.insert(QStringLiteral("quoteSegments"), emojiSegmentsToVariant(content.quoteSegments));
	map.insert(QStringLiteral("summary"), content.summary);
	map.insert(QStringLiteral("amount"), content.amount);
	map.insert(QStringLiteral("note"), content.note);
	map.insert(QStringLiteral("label"), content.label);
	map.insert(QStringLiteral("unavailableReason"), content.unavailableReason);
	map.insert(QStringLiteral("fileSize"), content.fileSize);
	map.insert(QStringLiteral("durationMs"), content.durationMs);
	map.insert(QStringLiteral("width"), content.width);
	map.insert(QStringLiteral("height"), content.height);
	map.insert(QStringLiteral("itemCount"), content.itemCount);
	map.insert(QStringLiteral("playable"), content.playable);
	map.insert(QStringLiteral("encrypted"), content.encrypted);
	map.insert(QStringLiteral("placeholder"), content.placeholder);
	return map;
}

static QVariantMap messageToVariant(const JViewMessage &message)
{
	const QDateTime moment = QDateTime::fromSecsSinceEpoch(message.createTime);
	QVariantMap map;
	map.insert(QStringLiteral("localId"), message.localId);
	map.insert(QStringLiteral("serverId"), message.serverId);
	map.insert(QStringLiteral("createTime"), message.createTime);
	map.insert(QStringLiteral("timeText"), moment.toString(QStringLiteral("MM-dd HH:mm")));
	map.insert(QStringLiteral("dayText"), moment.toString(QStringLiteral("yyyy-MM-dd")));
	map.insert(QStringLiteral("fullTime"), moment.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
	map.insert(QStringLiteral("type"), static_cast<int>(message.type));
	map.insert(QStringLiteral("rawType"), static_cast<uint>(message.rawType));
	map.insert(QStringLiteral("rawSubType"), static_cast<uint>(message.rawSubType));
	map.insert(QStringLiteral("isSelf"), message.isSelf);
	map.insert(QStringLiteral("isGroup"), message.isGroup);
	map.insert(QStringLiteral("senderUserName"), message.senderUserName);
	map.insert(QStringLiteral("senderName"), message.senderName);
	map.insert(QStringLiteral("content"), contentToVariant(message.content));
	return map;
}

static QVariantMap conversationToVariant(const JViewConversation &conversation)
{
	const QDateTime moment = QDateTime::fromSecsSinceEpoch(conversation.lastTime);
	QVariantMap map;
	map.insert(QStringLiteral("talker"), conversation.talker);
	map.insert(QStringLiteral("name"), conversation.name);
	map.insert(QStringLiteral("preview"), conversation.preview);
	map.insert(QStringLiteral("previewSegments"), emojiSegmentsToVariant(conversation.previewSegments));
	map.insert(QStringLiteral("lastTime"), conversation.lastTime);
	map.insert(QStringLiteral("timeText"), moment.toString(QStringLiteral("MM-dd HH:mm")));
	map.insert(QStringLiteral("unreadCount"), conversation.unreadCount);
	map.insert(QStringLiteral("messageCount"), conversation.messageCount);
	map.insert(QStringLiteral("hidden"), conversation.hidden);
	map.insert(QStringLiteral("kind"), static_cast<int>(conversation.type));
	return map;
}

static QVariantMap contactToVariant(const JViewContact &contact)
{
	QVariantMap map;
	map.insert(QStringLiteral("userName"), contact.userName);
	map.insert(QStringLiteral("name"), contact.name);
	map.insert(QStringLiteral("alias"), contact.alias);
	map.insert(QStringLiteral("remark"), contact.remark);
	map.insert(QStringLiteral("category"), static_cast<int>(contact.category));
	map.insert(QStringLiteral("hasChatHistory"), contact.hasChatHistory);
	return map;
}

static QVariantMap personInfoToVariant(const JViewPersonInfo &info)
{
	QVariantMap map;
	map.insert(QStringLiteral("userName"), info.userName);
	map.insert(QStringLiteral("displayName"), info.displayName);
	map.insert(QStringLiteral("nickName"), info.nickName);
	map.insert(QStringLiteral("remark"), info.remark);
	map.insert(QStringLiteral("alias"), info.alias);
	map.insert(QStringLiteral("category"), static_cast<int>(info.category));
	map.insert(QStringLiteral("isSelf"), info.isSelf);
	map.insert(QStringLiteral("known"), info.known);
	map.insert(QStringLiteral("hasChatHistory"), info.hasChatHistory);
	return map;
}

static QVariantMap hitToVariant(const JViewSearchHit &hit)
{
	const QDateTime moment = QDateTime::fromSecsSinceEpoch(hit.createTime);
	QVariantMap map;
	map.insert(QStringLiteral("talker"), hit.talker);
	map.insert(QStringLiteral("conversationName"), hit.conversationName);
	map.insert(QStringLiteral("preview"), singleLine(hit.preview));
	map.insert(QStringLiteral("createTime"), hit.createTime);
	map.insert(QStringLiteral("localId"), hit.localId);
	map.insert(QStringLiteral("timeText"), moment.toString(QStringLiteral("yyyy-MM-dd HH:mm")));
	map.insert(QStringLiteral("fullTime"), moment.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
	return map;
}

static QVariantList convertMessages(const QList<JViewMessage> &items)
{
	QVariantList list;
	list.reserve(items.size());
	for (const JViewMessage &item : items)
		list.append(messageToVariant(item));
	return list;
}

static QVariantMap analyticsReportToVariant(const JViewAnalyticsReport &report)
{
	QVariantMap map;
	map.insert(QStringLiteral("conversationScope"), report.conversationScope);
	map.insert(QStringLiteral("talker"), report.talker);
	map.insert(QStringLiteral("fromTime"), report.fromTime);
	map.insert(QStringLiteral("toTime"), report.toTime);
	map.insert(QStringLiteral("total"), report.total);
	map.insert(QStringLiteral("sent"), report.sent);
	map.insert(QStringLiteral("received"), report.received);
	map.insert(QStringLiteral("textCount"), report.textCount);
	map.insert(QStringLiteral("textChars"), report.textChars);
	map.insert(QStringLiteral("conversations"), report.conversations);
	map.insert(QStringLiteral("activeDays"), report.activeDays);
	map.insert(QStringLiteral("firstTime"), report.firstTime);
	map.insert(QStringLiteral("lastTime"), report.lastTime);
	map.insert(QStringLiteral("maxDayCount"), report.maxDayCount);
	map.insert(QStringLiteral("peakHour"), static_cast<int>(report.peakHour));
	map.insert(QStringLiteral("longestStreakDays"), static_cast<int>(report.longestStreakDays));
	map.insert(QStringLiteral("longestGapDays"), static_cast<int>(report.longestGapDays));
	map.insert(QStringLiteral("sentAvailable"), report.sentAvailable);
	map.insert(QStringLiteral("keywordsAvailable"), report.keywordsAvailable);
	map.insert(QStringLiteral("keywordsTruncated"), report.keywordsTruncated);
	map.insert(QStringLiteral("emojisAvailable"), report.emojisAvailable);
	map.insert(QStringLiteral("emojisTruncated"), report.emojisTruncated);
	map.insert(QStringLiteral("partial"), report.partial);
	map.insert(QStringLiteral("failedTables"), static_cast<int>(report.failedTables));
	map.insert(QStringLiteral("scannedTables"), static_cast<int>(report.scannedTables));
	map.insert(QStringLiteral("skippedTables"), static_cast<int>(report.skippedTables));
	map.insert(QStringLiteral("skippedRows"), static_cast<int>(report.skippedRows));
	QVariantList days;
	days.reserve(report.days.size());
	for (const JViewAnalyticsDayCount &day : report.days)
	{
		QVariantMap item;
		item.insert(QStringLiteral("day"), day.day);
		item.insert(QStringLiteral("count"), day.count);
		item.insert(QStringLiteral("sent"), day.sent);
		days.append(item);
	}
	map.insert(QStringLiteral("days"), days);
	QVariantList hours;
	hours.reserve(report.hours.size());
	for (const JViewAnalyticsHourCount &hour : report.hours)
	{
		QVariantMap item;
		item.insert(QStringLiteral("hour"), static_cast<int>(hour.hour));
		item.insert(QStringLiteral("count"), hour.count);
		item.insert(QStringLiteral("sent"), hour.sent);
		hours.append(item);
	}
	map.insert(QStringLiteral("hours"), hours);
	QVariantList types;
	types.reserve(report.types.size());
	for (const JViewAnalyticsTypeCount &type : report.types)
	{
		QVariantMap item;
		item.insert(QStringLiteral("type"), static_cast<int>(type.type));
		item.insert(QStringLiteral("count"), type.count);
		types.append(item);
	}
	map.insert(QStringLiteral("types"), types);
	QVariantList conversations;
	conversations.reserve(report.topConversations.size());
	for (const JViewAnalyticsConversation &conversation : report.topConversations)
	{
		QVariantMap item;
		item.insert(QStringLiteral("talker"), conversation.talker);
		item.insert(QStringLiteral("name"), conversation.displayName);
		item.insert(QStringLiteral("count"), conversation.count);
		item.insert(QStringLiteral("sent"), conversation.sent);
		item.insert(QStringLiteral("firstTime"), conversation.firstTime);
		item.insert(QStringLiteral("lastTime"), conversation.lastTime);
		item.insert(QStringLiteral("activeDays"), static_cast<int>(conversation.activeDays));
		item.insert(QStringLiteral("share"), report.total > 0 ? static_cast<double>(conversation.count) / report.total : 0.0);
		conversations.append(item);
	}
	map.insert(QStringLiteral("topConversations"), conversations);
	QVariantList keywords;
	keywords.reserve(report.keywords.size());
	for (const JViewAnalyticsKeyword &keyword : report.keywords)
	{
		QVariantMap item;
		item.insert(QStringLiteral("word"), keyword.word);
		item.insert(QStringLiteral("count"), keyword.count);
		keywords.append(item);
	}
	map.insert(QStringLiteral("keywords"), keywords);
	QVariantList emojis;
	emojis.reserve(report.emojis.size());
	for (const JViewAnalyticsEmoji &emoji : report.emojis)
	{
		QVariantMap item;
		item.insert(QStringLiteral("label"), emoji.label);
		item.insert(QStringLiteral("count"), emoji.count);
		item.insert(QStringLiteral("emojiId"), emoji.emojiId);
		item.insert(QStringLiteral("emojiAsset"), emoji.emojiAsset);
		emojis.append(item);
	}
	map.insert(QStringLiteral("emojis"), emojis);
	return map;
}

JViewerController::JViewerController(const ComPtr<IJWeChatDBViewManager> &manager, const ComPtr<IJViewPresenter> &presenter, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
    , m_presenter(presenter)
{
	m_taskHost = new QObject();
	m_taskHost->moveToThread(&m_taskThread);
	connect(&m_taskThread, &QThread::finished, m_taskHost, &QObject::deleteLater);
	m_taskThread.start();
	m_avatarTimer = new QTimer(this);
	m_avatarTimer->setSingleShot(true);
	m_avatarTimer->setInterval(120);
	connect(m_avatarTimer, &QTimer::timeout, this, [this]() {
		++m_avatarRevision;
		emit avatarRevisionChanged();
	});
	if (m_manager == nullptr)
		JUNUOLOG_ERROR("the database view manager is unavailable");
	else
		JUNUOLOG_DEBUG("database view manager resolved");
	if (m_presenter == nullptr)
		JUNUOLOG_ERROR("the view presenter is unavailable");
}

JViewerController::~JViewerController()
{
	m_shuttingDown.store(true);
	++m_generation;
	if (m_analyticsCancel != nullptr)
		m_analyticsCancel->store(true);
	++m_analyticsGeneration;
	if (m_manager != nullptr)
		m_manager->shutdown();
	if (m_taskHost != nullptr)
		QMetaObject::invokeMethod(m_taskHost, [this]() {
			if (m_manager != nullptr)
				m_manager->closeDatabase();
			m_taskThread.quit();
		}, Qt::QueuedConnection);
	m_taskThread.wait();
	JAvatarImageProvider::clear();
}

QString JViewerController::state() const
{
	return m_state;
}

bool JViewerController::detected() const
{
	return m_detected;
}

QString JViewerController::detectedPath() const
{
	return m_detectedPath;
}

QString JViewerController::detectedSource() const
{
	return m_detectedSource;
}

QString JViewerController::databasePath() const
{
	return m_databasePath;
}

QString JViewerController::versionLabel() const
{
	return m_versionLabel;
}

QString JViewerController::selfName() const
{
	return m_selfName;
}

QString JViewerController::selfTalker() const
{
	return m_selfTalker;
}

QVariantList JViewerController::conversations() const
{
	return m_conversations;
}

QVariantList JViewerController::contacts() const
{
	return m_contacts;
}

QVariantList JViewerController::contactSummary() const
{
	return m_contactSummary;
}

int JViewerController::contactRevision() const
{
	return m_contactRevision;
}

QVariantList JViewerController::members() const
{
	return m_members;
}

QVariantList JViewerController::messages() const
{
	return m_messages;
}

QString JViewerController::currentTalker() const
{
	return m_currentTalker;
}

QString JViewerController::currentTitle() const
{
	return m_currentTitle;
}

int JViewerController::currentKind() const
{
	return m_currentKind;
}

int JViewerController::messageCount() const
{
	return m_messageCount;
}

bool JViewerController::hasOlder() const
{
	return m_hasOlder;
}

bool JViewerController::loading() const
{
	return m_loading;
}

QVariantList JViewerController::searchResults() const
{
	return m_searchResults;
}

bool JViewerController::searching() const
{
	return m_searching;
}

QString JViewerController::errorText() const
{
	return m_errorText;
}

int JViewerController::avatarRevision() const
{
	return m_avatarRevision;
}
qint64 JViewerController::focusLocalId() const
{
	return m_focusLocalId;
}

bool JViewerController::analyticsBusy() const
{
	return m_analyticsBusy;
}

QVariantMap JViewerController::analyticsReport() const
{
	return m_analyticsReport;
}

QString JViewerController::analyticsError() const
{
	return m_analyticsError;
}

void JViewerController::post(const std::function<void()> &task)
{
	QMetaObject::invokeMethod(m_taskHost, [this, task]() {
		if (m_shuttingDown.load())
			return;
		try
		{
			task();
		}
		catch (const std::exception &exception)
		{
			reportTaskFailure(QString::fromUtf8(exception.what()));
		}
		catch (...)
		{
			reportTaskFailure(QStringLiteral("未知错误"));
		}
	}, Qt::QueuedConnection);
}

void JViewerController::reportTaskFailure(const QString &message)
{
	const QString detail = message.isEmpty() ? QStringLiteral("未知错误") : message;
	QMetaObject::invokeMethod(this, [this, detail]() {
		if (m_shuttingDown.load())
			return;
		if (m_loading)
		{
			m_loading = false;
			emit loadingChanged();
		}
		if (m_searching)
		{
			m_searching = false;
			emit searchChanged();
		}
		if (m_analyticsBusy)
		{
			m_analyticsCancel.reset();
			m_analyticsBusy = false;
			emit analyticsChanged();
		}
		setError(QStringLiteral("操作失败：%1").arg(detail));
	}, Qt::QueuedConnection);
}

void JViewerController::setState(const QString &state)
{
	if (m_state == state)
		return;
	m_state = state;
	emit stateChanged();
}

void JViewerController::setError(const QString &message)
{
	m_errorText = message;
	emit errorChanged();
}

void JViewerController::setMessageCount(int count)
{
	if (m_messageCount == count)
		return;
	m_messageCount = count;
	emit messageCountChanged();
}

void JViewerController::setHasOlder(bool hasOlder)
{
	if (m_hasOlder == hasOlder)
		return;
	m_hasOlder = hasOlder;
	emit hasOlderChanged();
}

void JViewerController::setFocusLocalId(qint64 localId)
{
	if (m_focusLocalId == localId)
		return;
	m_focusLocalId = localId;
	emit focusChanged();
}

void JViewerController::consumeFocus()
{
	setFocusLocalId(0);
}

void JViewerController::resetConversation()
{
	m_messages.clear();
	m_currentTalker.clear();
	m_currentTitle.clear();
	m_currentKind = 0;
	setMessageCount(0);
	setHasOlder(false);
	m_firstTime = 0;
	m_firstLocalId = 0;
	setFocusLocalId(0);
	++m_loadingToken;
	if (m_loading)
	{
		m_loading = false;
		emit loadingChanged();
	}
	emit messagesChanged();
	emit conversationChanged();
}

void JViewerController::probeExisting(const QString &wxidHint)
{
	if (m_manager == nullptr)
	{
		setError(QStringLiteral("查阅组件初始化失败"));
		return;
	}
	setState(QStringLiteral("probing"));
	JUNUOLOG_DEBUG("probing for a merged database: wxid='{}'", wxidHint.toStdString());
	const quint64 generation = ++m_generation;
	const QString hint = wxidHint;
	post([this, hint, generation]() {
		JViewLocation location;
		const bool found = m_manager->locateDatabase(hint, QString(), &location);
		const QString path = found ? location.path : QString();
		const QString source = found ? location.sourceLabel : QString();
		if (found)
			JUNUOLOG_DEBUG("detected the merged database '{}' ({})", path.toStdString(), source.toStdString());
		else
			JUNUOLOG_DEBUG("no merged database was detected for wxid '{}'", hint.toStdString());
		QMetaObject::invokeMethod(this, [this, found, path, source, generation]() {
			if (generation != m_generation.load())
				return;
			m_detected = found;
			m_detectedPath = path;
			m_detectedSource = source;
			emit detectedChanged();
			setState(QStringLiteral("idle"));
		}, Qt::QueuedConnection);
	});
}

bool JViewerController::openDatabase(const QString &path)
{
	if (m_manager == nullptr)
	{
		setError(QStringLiteral("查阅组件初始化失败"));
		return false;
	}
	if (m_state == QStringLiteral("opening"))
		return false;
	m_errorText.clear();
	emit errorChanged();
	if (m_analyticsCancel != nullptr)
	{
		m_analyticsCancel->store(true);
		m_analyticsCancel.reset();
	}
	++m_analyticsGeneration;
	m_analyticsBusy = false;
	m_analyticsReport.clear();
	m_analyticsError.clear();
	emit analyticsChanged();
	setState(QStringLiteral("opening"));
	m_loading = true;
	emit loadingChanged();
	const quint64 loadingToken = ++m_loadingToken;
	++m_searchToken;
	if (m_searching)
	{
		m_searching = false;
		emit searchChanged();
	}
	const quint64 generation = ++m_generation;
	QString target = path;
	if (target.startsWith(QStringLiteral("file:")))
		target = QUrl(target).toLocalFile();
	post([this, target, generation, loadingToken]() {
		QString resolved = target;
		if (!resolved.isEmpty() && QFileInfo(resolved).isDir())
			resolved = QDir(resolved).filePath(QStringLiteral("merged_db.db"));
		JUNUOLOG_INFO("opening the database '{}'", resolved.toStdString());
		if (m_manager->isOpen())
			m_manager->closeDatabase();
		JViewDatabaseInfo info;
		QString errorMessage;
		const bool opened = m_manager->openDatabase(resolved, &info, &errorMessage);
		if (!opened)
			JUNUOLOG_ERROR("failed to open the database '{}': {}", resolved.toStdString(), errorMessage.toStdString());
		QVariantList conversations;
		QVariantList contacts;
		QVariantList contactSummary;
		QList<JViewContact> contactItems;
		QList<JViewConversation> conversationItems;
		if (opened)
		{
			QString conversationError;
			if (m_manager->getConversations(&conversationItems, &conversationError))
			{
				conversations.reserve(conversationItems.size());
				for (const JViewConversation &item : conversationItems)
					conversations.append(conversationToVariant(item));
			}
			QString contactError;
			if (m_manager->getContacts(&contactItems, &contactError))
			{
				QList<JViewContactCategoryStat> stats;
				if (m_presenter != nullptr)
					stats = m_presenter->summarizeContacts(contactItems);
				contactSummary.reserve(stats.size());
				for (const JViewContactCategoryStat &stat : stats)
				{
					QVariantMap map;
					map.insert(QStringLiteral("category"), static_cast<int>(stat.category));
					map.insert(QStringLiteral("total"), stat.total);
					map.insert(QStringLiteral("withChatHistory"), stat.withChatHistory);
					contactSummary.append(map);
				}
				contacts.reserve(contactItems.size());
				for (const JViewContact &item : contactItems)
					contacts.append(contactToVariant(item));
			}
		}
		const QString databasePath = opened ? info.databasePath : QString();
		const QString versionLabel = opened ? info.versionLabel : QString();
		const QString selfTalker = opened ? m_manager->getSelfUserName() : QString();
		QMetaObject::invokeMethod(this,
		    [this, opened, conversations, conversationItems, contacts, contactSummary, contactItems, databasePath, versionLabel,
		        selfTalker, errorMessage, generation, loadingToken]() {
			const bool current = generation == m_generation.load();
			if (loadingToken == m_loadingToken)
			{
				m_loading = false;
				emit loadingChanged();
			}
			if (!current)
				return;
			if (!opened)
			{
				setState(QStringLiteral("error"));
				setError(errorMessage.isEmpty() ? QStringLiteral("无法打开数据库文件") : errorMessage);
				return;
			}
			m_state.clear();
			m_databasePath = databasePath;
			m_versionLabel = versionLabel;
			m_conversations = conversations;
			m_conversationItems = conversationItems;
			m_contacts = contacts;
			m_contactSummary = contactSummary;
			m_contactItems = contactItems;
			m_selfTalker = selfTalker;
			if (selfTalker.isEmpty() || m_presenter == nullptr)
				m_selfName.clear();
			else
				m_selfName = m_presenter->describePerson(selfTalker, contactFor(selfTalker), selfTalker, true, false).displayName;
			m_collapsedContactGroups.clear();
			++m_contactRevision;
			emit contactRevisionChanged();
			m_avatarRequested.clear();
			JAvatarImageProvider::clear();
			++m_avatarRevision;
			m_analyticsReport.clear();
			m_analyticsError.clear();
			emit analyticsChanged();
			m_detected = true;
			m_detectedPath = databasePath;
			if (m_detectedSource.isEmpty())
				m_detectedSource = QStringLiteral("手动选择");
			resetConversation();
			JUNUOLOG_INFO("database ready: path='{}', version='{}', conversations={}, contacts={}", databasePath.toStdString(),
				versionLabel.toStdString(), conversations.size(), contacts.size());
			emit databaseChanged();
			emit conversationsChanged();
			emit contactsChanged();
			emit detectedChanged();
			setState(QStringLiteral("ready"));
		}, Qt::QueuedConnection);
	});
	return true;
}

void JViewerController::closeDatabase()
{
	if (m_manager == nullptr)
		return;
	JUNUOLOG_DEBUG("closing the database");
	++m_generation;
	if (m_analyticsCancel != nullptr)
	{
		m_analyticsCancel->store(true);
		m_analyticsCancel.reset();
	}
	++m_analyticsGeneration;
	post([this]() { m_manager->closeDatabase(); });
	m_detected = false;
	m_detectedPath.clear();
	m_detectedSource.clear();
	m_databasePath.clear();
	m_versionLabel.clear();
	m_selfName.clear();
	m_selfTalker.clear();
	m_conversations.clear();
	m_conversationItems.clear();
	m_contacts.clear();
	m_contactSummary.clear();
	m_contactItems.clear();
	m_collapsedContactGroups.clear();
	++m_contactRevision;
	m_avatarRequested.clear();
	JAvatarImageProvider::clear();
	++m_avatarRevision;
	m_analyticsReport.clear();
	m_analyticsError.clear();
	m_analyticsBusy = false;
	emit analyticsChanged();
	++m_searchToken;
	m_searching = false;
	resetConversation();
	m_searchResults.clear();
	emit detectedChanged();
	emit databaseChanged();
	emit conversationsChanged();
	emit contactsChanged();
	emit contactRevisionChanged();
	emit searchChanged();
	setState(QStringLiteral("idle"));
}

void JViewerController::selectConversation(const QString &talker)
{
	if (m_manager == nullptr || talker.isEmpty())
		return;
	if (talker == m_currentTalker && !m_messages.isEmpty())
		return;
	const QVariantMap conversation = conversationFor(talker);
	QString title = conversation.value(QStringLiteral("name")).toString();
	const int kind = conversation.value(QStringLiteral("kind")).toInt();
	if (title.isEmpty())
		title = talker;
	m_currentTalker = talker;
	m_currentTitle = title;
	m_currentKind = kind;
	m_messages.clear();
	setMessageCount(0);
	setHasOlder(false);
	m_firstTime = 0;
	m_firstLocalId = 0;
	setFocusLocalId(0);
	m_loading = true;
	emit messagesChanged();
	emit conversationChanged();
	emit loadingChanged();
	const quint64 loadingToken = ++m_loadingToken;
	const quint64 generation = ++m_generation;
	post([this, talker, generation, loadingToken]() {
		JViewMessageQuery query;
		query.limit = 50;
		query.older = true;
		QList<JViewMessage> items;
		JViewMessagePage page;
		QString errorMessage;
		const bool loaded = m_manager->loadMessages(talker, query, &items, &page, &errorMessage);
		int count = 0;
		QString countError;
		m_manager->countMessages(talker, &count, &countError);
		const QVariantList list = loaded ? convertMessages(items) : QVariantList();
		const qint64 firstTime = items.isEmpty() ? 0 : items.first().createTime;
		const qint64 firstLocalId = items.isEmpty() ? 0 : items.first().localId;
		const bool hasOlder = loaded ? page.hasOlder : false;
		QMetaObject::invokeMethod(this, [this, list, count, hasOlder, firstTime, firstLocalId, errorMessage, loaded, generation, loadingToken]() {
			const bool current = generation == m_generation.load();
			if (loadingToken == m_loadingToken)
			{
				m_loading = false;
				emit loadingChanged();
			}
			if (!current)
				return;
			if (!loaded)
			{
				setError(errorMessage);
				return;
			}
			m_messages = list;
			setMessageCount(count);
			setHasOlder(hasOlder);
			m_firstTime = firstTime;
			m_firstLocalId = firstLocalId;
			emit messagesChanged();
		}, Qt::QueuedConnection);
	});
}

void JViewerController::loadOlder()
{
	if (m_manager == nullptr || m_currentTalker.isEmpty() || !m_hasOlder || m_loading)
		return;
	setFocusLocalId(0);
	m_loading = true;
	emit loadingChanged();
	const quint64 loadingToken = ++m_loadingToken;
	const quint64 generation = m_generation.load();
	const QString talker = m_currentTalker;
	const qint64 beforeTime = m_firstTime;
	const qint64 beforeLocalId = m_firstLocalId;
	post([this, talker, beforeTime, beforeLocalId, generation, loadingToken]() {
		JViewMessageQuery query;
		query.limit = 50;
		query.older = true;
		query.beforeTime = beforeTime;
		query.beforeLocalId = beforeLocalId;
		QList<JViewMessage> items;
		JViewMessagePage page;
		QString errorMessage;
		const bool loaded = m_manager->loadMessages(talker, query, &items, &page, &errorMessage);
		const QVariantList list = loaded ? convertMessages(items) : QVariantList();
		const qint64 firstTime = items.isEmpty() ? beforeTime : items.first().createTime;
		const qint64 firstLocalId = items.isEmpty() ? beforeLocalId : items.first().localId;
		const bool hasOlder = loaded ? page.hasOlder : false;
		const int added = list.size();
		QMetaObject::invokeMethod(this, [this, list, hasOlder, firstTime, firstLocalId, added, errorMessage, loaded, generation, loadingToken]() {
			const bool current = generation == m_generation.load();
			if (loadingToken == m_loadingToken)
			{
				m_loading = false;
				emit loadingChanged();
			}
			if (!current)
				return;
			if (!loaded)
			{
				setError(errorMessage);
				return;
			}
			m_messages = list + m_messages;
			setHasOlder(hasOlder);
			m_firstTime = firstTime;
			m_firstLocalId = firstLocalId;
			emit messagesPrepended(added);
			emit messagesChanged();
		}, Qt::QueuedConnection);
	});
}

void JViewerController::loadAround(qint64 createTime, qint64 localId)
{
	if (m_manager == nullptr || m_currentTalker.isEmpty())
		return;
	m_loading = true;
	emit loadingChanged();
	setFocusLocalId(0);
	const quint64 loadingToken = ++m_loadingToken;
	const quint64 generation = ++m_generation;
	const QString talker = m_currentTalker;
	post([this, talker, createTime, localId, generation, loadingToken]() {
		QList<JViewMessage> items;
		QString errorMessage;
		const bool loaded = m_manager->loadMessagesAround(talker, createTime, localId, 25, &items, &errorMessage);
		const QVariantList list = loaded ? convertMessages(items) : QVariantList();
		const qint64 firstTime = items.isEmpty() ? 0 : items.first().createTime;
		const qint64 firstLocalId = items.isEmpty() ? 0 : items.first().localId;
		QMetaObject::invokeMethod(this, [this, list, firstTime, firstLocalId, localId, errorMessage, loaded, generation, loadingToken]() {
			const bool current = generation == m_generation.load();
			if (loadingToken == m_loadingToken)
			{
				m_loading = false;
				emit loadingChanged();
			}
			if (!current)
				return;
			if (!loaded)
			{
				setError(errorMessage);
				return;
			}
			m_messages = list;
			setHasOlder(true);
			m_firstTime = firstTime;
			m_firstLocalId = firstLocalId;
			setFocusLocalId(localId);
			emit messagesChanged();
		}, Qt::QueuedConnection);
	});
}

void JViewerController::search(const QString &keyword, const QString &talker)
{
	if (m_manager == nullptr)
		return;
	const QString trimmed = keyword.trimmed();
	if (trimmed.isEmpty())
	{
		m_searchResults.clear();
		emit searchChanged();
		return;
	}
	m_searching = true;
	emit searchChanged();
	const quint64 searchToken = ++m_searchToken;
	const quint64 generation = ++m_generation;
	post([this, trimmed, talker, generation, searchToken]() {
		QList<JViewSearchHit> hits;
		QString errorMessage;
		const bool searched = m_manager->searchMessages(trimmed, talker, 200, &hits, &errorMessage);
		QVariantList list;
		if (searched)
		{
			list.reserve(hits.size());
			for (const JViewSearchHit &hit : hits)
				list.append(hitToVariant(hit));
		}
		const QString error = searched ? QString() : errorMessage;
		QMetaObject::invokeMethod(this, [this, list, error, generation, searchToken]() {
			const bool searchCurrent = searchToken == m_searchToken;
			const bool current = generation == m_generation.load() && searchCurrent;
			if (searchCurrent)
			{
				m_searching = false;
				if (!current)
					emit searchChanged();
			}
			if (!current)
				return;
			m_searchResults = list;
			if (!error.isEmpty())
				setError(error);
			emit searchChanged();
		}, Qt::QueuedConnection);
	});
}

void JViewerController::clearSearch()
{
	++m_searchToken;
	m_searching = false;
	m_searchResults.clear();
	emit searchChanged();
}

void JViewerController::requestAvatar(const QString &userName)
{
	if (m_manager == nullptr || userName.isEmpty())
		return;
	if (m_avatarRequested.contains(userName))
		return;
	m_avatarRequested.insert(userName);
	post([this, userName]() {
		QByteArray data;
		QString errorMessage;
		bool loaded = m_manager->loadAvatar(userName, &data, &errorMessage);
		QImage image;
		if (loaded && !data.isEmpty())
			loaded = image.loadFromData(data);
		if (!loaded || image.isNull())
		{
			QMetaObject::invokeMethod(this, [this, userName]() {
				m_avatarRequested.remove(userName);
			}, Qt::QueuedConnection);
			return;
		}
		JAvatarImageProvider::setImage(userName, image);
		QMetaObject::invokeMethod(this, [this, userName]() {
			if (m_avatarTimer != nullptr && !m_avatarTimer->isActive())
				m_avatarTimer->start();
			emit avatarLoaded(userName);
		}, Qt::QueuedConnection);
	});
}

void JViewerController::loadMembers(const QString &room)
{
	if (m_manager == nullptr || room.isEmpty())
		return;
	const quint64 generation = m_generation.load();
	post([this, room, generation]() {
		QList<JViewGroupMember> items;
		QString errorMessage;
		const bool loaded = m_manager->getGroupMembers(room, &items, &errorMessage);
		QVariantList list;
		if (loaded)
		{
			list.reserve(items.size());
			for (const JViewGroupMember &item : items)
			{
				QVariantMap map;
				map.insert(QStringLiteral("userName"), item.userName);
				map.insert(QStringLiteral("name"), item.name);
				map.insert(QStringLiteral("hasChatHistory"), item.hasChatHistory);
				list.append(map);
			}
		}
		QMetaObject::invokeMethod(this, [this, list, generation]() {
			if (generation != m_generation.load())
				return;
			m_members = list;
			emit membersChanged();
		}, Qt::QueuedConnection);
	});
}

QVariantList JViewerController::contactRows(const QString &query, int categoryFilter) const
{
	if (m_presenter == nullptr)
		return QVariantList();
	const QList<JViewContactRow> rows = m_presenter->buildContactRows(m_contactItems, query, categoryFilter, m_collapsedContactGroups);
	QVariantList list;
	list.reserve(rows.size());
	for (const JViewContactRow &row : rows)
	{
		QVariantMap map;
		map.insert(QStringLiteral("header"), row.header);
		map.insert(QStringLiteral("category"), static_cast<int>(row.category));
		map.insert(QStringLiteral("hasChatHistory"), row.hasChatHistory);
		map.insert(QStringLiteral("count"), row.count);
		map.insert(QStringLiteral("collapsed"), row.collapsed);
		map.insert(QStringLiteral("groupKey"), m_presenter->makeGroupKey(row.category, row.hasChatHistory));
		map.insert(QStringLiteral("contact"), contactToVariant(row.header ? JViewContact() : row.contact));
		list.append(map);
	}
	return list;
}

QVariantMap JViewerController::personInfo(const QString &userName, const QString &fallbackName) const
{
	if (m_presenter == nullptr)
		return QVariantMap();
	const JViewContact contact = contactFor(userName);
	const QString talker = !contact.userName.isEmpty() ? contact.userName : userName;
	const QVariantMap conversation = conversationFor(talker);
	const bool isSelf = !userName.isEmpty() && userName == m_selfTalker;
	const JViewPersonInfo info = m_presenter->describePerson(userName, contact, fallbackName, isSelf, !conversation.isEmpty());
	QVariantMap map = personInfoToVariant(info);
	map.insert(QStringLiteral("hasConversation"), !conversation.isEmpty());
	map.insert(QStringLiteral("messageCount"), conversation.value(QStringLiteral("messageCount")));
	map.insert(QStringLiteral("lastTime"), conversation.value(QStringLiteral("lastTime")));
	map.insert(QStringLiteral("timeText"), conversation.value(QStringLiteral("timeText")));
	map.insert(QStringLiteral("kind"), conversation.value(QStringLiteral("kind")));
	return map;
}

JViewContact JViewerController::contactFor(const QString &userName) const
{
	if (userName.isEmpty())
		return JViewContact();
	for (const JViewContact &item : m_contactItems)
	{
		if (item.userName == userName)
			return item;
	}
	return JViewContact();
}

QVariantMap JViewerController::conversationFor(const QString &talker) const
{
	if (talker.isEmpty())
		return QVariantMap();
	for (const QVariant &entry : m_conversations)
	{
		const QVariantMap map = entry.toMap();
		if (map.value(QStringLiteral("talker")).toString() == talker)
			return map;
	}
	return QVariantMap();
}

void JViewerController::toggleContactGroup(const QString &groupKey)
{
	if (groupKey.isEmpty())
		return;
	if (m_collapsedContactGroups.contains(groupKey))
		m_collapsedContactGroups.remove(groupKey);
	else
		m_collapsedContactGroups.insert(groupKey);
	++m_contactRevision;
	emit contactRevisionChanged();
}

void JViewerController::buildAnalytics(const QVariantMap &request)
{
	if (m_manager == nullptr)
	{
		m_analyticsError = QStringLiteral("查阅组件初始化失败");
		emit analyticsChanged();
		return;
	}
	if (m_databasePath.isEmpty())
	{
		m_analyticsError = QStringLiteral("请先打开数据库");
		emit analyticsChanged();
		return;
	}
	JViewAnalyticsRequest analyticsRequest;
	analyticsRequest.fromTime = request.value(QStringLiteral("fromTime")).toLongLong();
	analyticsRequest.toTime = request.value(QStringLiteral("toTime")).toLongLong();
	analyticsRequest.includeKeywords = request.value(QStringLiteral("includeKeywords"), true).toBool();
	analyticsRequest.keywordLimit = static_cast<std::uint32_t>(request.value(QStringLiteral("keywordLimit"), 50).toInt());
	analyticsRequest.includeEmojis = request.value(QStringLiteral("includeEmojis"), true).toBool();
	analyticsRequest.emojiLimit = static_cast<std::uint32_t>(request.value(QStringLiteral("emojiLimit"), 50).toInt());
	analyticsRequest.topConversationLimit = static_cast<std::uint32_t>(request.value(QStringLiteral("topLimit"), 20).toInt());
	const int scope = request.value(QStringLiteral("scope"), 0).toInt();
	QList<JViewConversation> items;
	if (scope == 0)
	{
		if (m_currentTalker.isEmpty())
		{
			m_analyticsError = QStringLiteral("请先打开一个会话");
			emit analyticsChanged();
			return;
		}
		analyticsRequest.conversationScope = true;
		analyticsRequest.talker = m_currentTalker;
	}
	else if (scope == 1)
	{
		const QVariantList values = request.value(QStringLiteral("talkers")).toList();
		QStringList talkers;
		talkers.reserve(values.size());
		for (const QVariant &value : values)
		{
			const QString talker = value.toString();
			if (!talker.isEmpty())
				talkers.append(talker);
		}
		if (talkers.isEmpty())
		{
			m_analyticsError = QStringLiteral("请选择要统计的会话");
			emit analyticsChanged();
			return;
		}
		analyticsRequest.talkers = talkers;
	}
	else
	{
		items = m_conversationItems;
	}
	if (m_analyticsCancel != nullptr)
		m_analyticsCancel->store(true);
	auto cancelToken = std::make_shared<std::atomic<bool>>(false);
	m_analyticsCancel = cancelToken;
	analyticsRequest.cancelToken = cancelToken;
	const quint64 generation = ++m_analyticsGeneration;
	m_analyticsBusy = true;
	m_analyticsError.clear();
	emit analyticsChanged();
	JUNUOLOG_INFO("analytics requested: scope={}, talkers={}, from={}, to={}, keywords={}, emojis={}", scope,
		static_cast<int>(analyticsRequest.talkers.size()), analyticsRequest.fromTime, analyticsRequest.toTime,
		analyticsRequest.includeKeywords, analyticsRequest.includeEmojis);
	post([this, analyticsRequest, items, generation]() {
		JViewAnalyticsReport report;
		QString errorMessage;
		const bool built = m_manager->buildAnalytics(analyticsRequest, items, &report, &errorMessage);
		const QVariantMap variant = built ? analyticsReportToVariant(report) : QVariantMap();
		QMetaObject::invokeMethod(this, [this, built, variant, errorMessage, generation]() {
			if (generation != m_analyticsGeneration.load())
				return;
			m_analyticsCancel.reset();
			m_analyticsBusy = false;
			if (!built)
				m_analyticsError = errorMessage;
			else
				m_analyticsReport = variant;
			JUNUOLOG_INFO("analytics finished: built={}, total={}, conversations={}, keywords={}, emojis={}",
				built, variant.value(QStringLiteral("total")).toLongLong(),
				static_cast<int>(variant.value(QStringLiteral("topConversations")).toList().size()),
				static_cast<int>(variant.value(QStringLiteral("keywords")).toList().size()),
				static_cast<int>(variant.value(QStringLiteral("emojis")).toList().size()));
			emit analyticsChanged();
		}, Qt::QueuedConnection);
	});
}

void JViewerController::cancelAnalytics()
{
	if (m_manager == nullptr || !m_analyticsBusy || m_analyticsCancel == nullptr)
		return;
	JUNUOLOG_DEBUG("cancelling the analytics report");
	m_analyticsCancel->store(true);
}
