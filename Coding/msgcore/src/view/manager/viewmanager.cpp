#include "view/manager/viewmanager.h"

#include <algorithm>

#include "emoji/emoji_text.h"
#include "view/common/previewbuilder.h"
#include "view/database/viewlocator.h"
#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("core.view");

static bool NotOpen(QString *errorMessage)
{
	if (errorMessage != nullptr)
		*errorMessage = QStringLiteral("尚未打开数据库");
	return false;
}

static bool Cancelled(QString *errorMessage)
{
	if (errorMessage != nullptr)
		*errorMessage = QStringLiteral("操作已取消");
	return false;
}

static bool FinishOperation(JDatabaseParser *databaseParser, bool succeeded, QString *errorMessage)
{
	if (databaseParser->isCancelled())
		return Cancelled(errorMessage);
	return succeeded;
}

static bool LimitError(std::uint32_t maximum, QString *errorMessage)
{
	if (errorMessage != nullptr)
		*errorMessage = QStringLiteral("请求数量超过上限 %1").arg(maximum);
	return false;
}

JWeChatDBViewManager::JWeChatDBViewManager() = default;

JWeChatDBViewManager::~JWeChatDBViewManager() = default;

JDatabaseParser *JWeChatDBViewManager::parser() const
{
	return m_dataset == nullptr ? nullptr : m_dataset->parser();
}

bool JWeChatDBViewManager::locateDatabase(const QString &wxidHint, const QString &resultPathHint, JViewLocation *location)
{
	return JViewLocator::locate(QString(), wxidHint, resultPathHint, location, nullptr);
}

bool JWeChatDBViewManager::openDatabase(const QString &path, JViewDatabaseInfo *info, QString *errorMessage)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_shutdownRequested.load())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("操作已取消");
		return false;
	}
	JUNUOLOG_INFO("opening the merged database '{}'", path.toStdString());
	if (info != nullptr)
		*info = JViewDatabaseInfo();
	auto dataset = std::make_unique<JViewDataset>();
	if (!dataset->open(path, info, errorMessage))
	{
		const QString reason = errorMessage != nullptr ? *errorMessage : QStringLiteral("unknown error");
		JUNUOLOG_ERROR("failed to open the merged database '{}': {}", path.toStdString(), reason.toStdString());
		return false;
	}
	if (m_shutdownRequested.load())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("操作已取消");
		return false;
	}
	m_dataset = std::move(dataset);
	m_conversations.clear();
	m_conversationsLoaded = false;
	JUNUOLOG_INFO("the merged database is open");
	return true;
}

void JWeChatDBViewManager::closeDatabase()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	JUNUOLOG_DEBUG("closing the merged database");
	m_dataset.reset();
	m_conversations.clear();
	m_conversationsLoaded = false;
}

bool JWeChatDBViewManager::isOpen()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_dataset != nullptr && m_dataset->isOpen();
}

bool JWeChatDBViewManager::getConversations(QList<JViewConversation> *items, QString *errorMessage)
{
	if (items == nullptr)
		return false;
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	databaseParser->resetCancel();
	const bool loaded = conversationsCached(databaseParser, items, errorMessage);
	return FinishOperation(databaseParser, loaded, errorMessage);
}

bool JWeChatDBViewManager::conversationsCached(JDatabaseParser *databaseParser, QList<JViewConversation> *items,
	QString *errorMessage)
{
	if (!m_conversationsLoaded)
	{
		QList<JViewConversation> loaded;
		if (!databaseParser->loadConversations(&loaded, errorMessage))
			return false;
		if (databaseParser->isCancelled())
			return false;
		for (JViewConversation &conversation : loaded)
		{
			conversation.preview = JPreviewBuilder::singleLine(conversation.preview);
			conversation.previewSegments = JEmojiText::split(conversation.preview);
		}
		m_conversations = loaded;
		m_conversationsLoaded = true;
		JUNUOLOG_DEBUG("loaded {} conversations", static_cast<int>(loaded.size()));
	}
	*items = m_conversations;
	return true;
}

bool JWeChatDBViewManager::getContacts(QList<JViewContact> *items, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	if (items == nullptr)
		return false;
	QList<JViewContact> contacts;
	const QHash<QString, JViewContact> &source = databaseParser->contactMap();
	contacts.reserve(source.size());
	for (auto it = source.cbegin(); it != source.cend(); ++it)
	{
		JViewContact contact = it.value();
		contact.name = databaseParser->displayName(contact.userName);
		contacts.push_back(contact);
	}
	std::sort(contacts.begin(), contacts.end(), [](const JViewContact &left, const JViewContact &right) {
		return QString::localeAwareCompare(left.name, right.name) < 0;
	});
	*items = contacts;
	return true;
}

bool JWeChatDBViewManager::getGroupMembers(const QString &room, QList<JViewGroupMember> *items, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	databaseParser->resetCancel();
	const bool loaded = databaseParser->loadGroupMembers(room, items, errorMessage);
	return FinishOperation(databaseParser, loaded, errorMessage);
}

bool JWeChatDBViewManager::loadMessages(const QString &talker, const JViewMessageQuery &query, QList<JViewMessage> *items,
	JViewMessagePage *page, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	if (query.limit > JViewLimits::MaxMessagePageSize)
		return LimitError(JViewLimits::MaxMessagePageSize, errorMessage);
	databaseParser->resetCancel();
	const bool loaded = databaseParser->loadMessages(talker, query, items, page, errorMessage);
	JUNUOLOG_DEBUG("loaded messages for '{}': success={}, items={}", talker.toStdString(), loaded, items != nullptr ? static_cast<int>(items->size()) : 0);
	return FinishOperation(databaseParser, loaded, errorMessage);
}

bool JWeChatDBViewManager::loadMessagesAround(const QString &talker, std::int64_t createTime,
	std::int64_t localId, std::int32_t radius, QList<JViewMessage> *items, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	if (radius > 0 && static_cast<std::uint32_t>(radius) > JViewLimits::MaxAroundRadius)
		return LimitError(JViewLimits::MaxAroundRadius, errorMessage);
	const std::uint32_t effective = radius <= 0 ? JViewLimits::DefaultAroundRadius : static_cast<std::uint32_t>(radius);
	databaseParser->resetCancel();
	const bool loaded = databaseParser->loadMessagesAround(talker, createTime, localId, effective, items, errorMessage);
	return FinishOperation(databaseParser, loaded, errorMessage);
}

bool JWeChatDBViewManager::countMessages(const QString &talker, std::int32_t *count, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	databaseParser->resetCancel();
	const bool loaded = databaseParser->countMessages(talker, count, errorMessage);
	return FinishOperation(databaseParser, loaded, errorMessage);
}

bool JWeChatDBViewManager::searchMessages(const QString &keyword, const QString &talker, std::int32_t limit,
	QList<JViewSearchHit> *items, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	if (limit > 0 && static_cast<std::uint32_t>(limit) > JViewLimits::MaxSearchLimit)
		return LimitError(JViewLimits::MaxSearchLimit, errorMessage);
	const std::uint32_t effective = limit <= 0 ? JViewLimits::DefaultSearchLimit : static_cast<std::uint32_t>(limit);
	databaseParser->resetCancel();
	const bool loaded = databaseParser->searchMessages(keyword, talker, effective, items, errorMessage);
	JUNUOLOG_DEBUG("search in '{}' finished: success={}, hits={}", talker.toStdString(), loaded, items != nullptr ? static_cast<int>(items->size()) : 0);
	return FinishOperation(databaseParser, loaded, errorMessage);
}

bool JWeChatDBViewManager::loadStats(JViewStats *stats, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	if (stats == nullptr)
		return false;
	JViewStats result;
	std::int64_t total = 0;
	databaseParser->resetCancel();
	if (!databaseParser->totalMessages(&total, errorMessage))
		return FinishOperation(databaseParser, false, errorMessage);
	result.totalMessages = total;
	result.contacts = static_cast<std::uint32_t>(databaseParser->contactMap().size());
	result.orphanMessageTables = databaseParser->orphanMessageTables();
	QList<JViewConversation> conversations;
	const bool loaded = conversationsCached(databaseParser, &conversations, errorMessage);
	if (!FinishOperation(databaseParser, loaded, errorMessage))
		return false;
	result.conversations = static_cast<std::uint32_t>(conversations.size());
	if (databaseParser->isCancelled())
		return Cancelled(errorMessage);
	*stats = result;
	JUNUOLOG_INFO("database stats: messages={}, contacts={}, conversations={}, orphanTables={}", result.totalMessages, result.contacts, result.conversations,
	              result.orphanMessageTables);
	return true;
}

bool JWeChatDBViewManager::buildAnalytics(const JViewAnalyticsRequest &request, const QList<JViewConversation> &conversations,
	JViewAnalyticsReport *report, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	if (report == nullptr)
		return false;
	if (conversations.isEmpty() && request.talkers.isEmpty() && !request.conversationScope)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("没有可统计的会话");
		return false;
	}
	databaseParser->resetCancel();
	const bool built = databaseParser->buildAnalytics(request, conversations, report, errorMessage);
	JUNUOLOG_INFO("analytics finished: success={}, scope={}, total={}, conversations={}, tables={}, keywords={}", built,
	              request.conversationScope, report->total, report->conversations, report->scannedTables, report->keywords.size());
	return FinishOperation(databaseParser, built, errorMessage);
}

bool JWeChatDBViewManager::loadAvatar(const QString &userName, QByteArray *imageBytes, QString *errorMessage)
{
	JDatabaseParser *databaseParser = parser();
	if (databaseParser == nullptr)
		return NotOpen(errorMessage);
	databaseParser->resetCancel();
	const bool loaded = databaseParser->loadAvatar(userName, imageBytes, errorMessage);
	return FinishOperation(databaseParser, loaded, errorMessage);
}

QString JWeChatDBViewManager::getSelfUserName()
{
	JDatabaseParser *databaseParser = parser();
	return databaseParser == nullptr ? QString() : databaseParser->selfUserName();
}

void JWeChatDBViewManager::cancel()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	JUNUOLOG_INFO("cancelling the pending database operation");
	JDatabaseParser *databaseParser = parser();
	if (databaseParser != nullptr)
		databaseParser->cancel();
}

void JWeChatDBViewManager::shutdown()
{
	m_shutdownRequested.store(true);
	std::lock_guard<std::mutex> lock(m_mutex);
	JUNUOLOG_INFO("shutting down the database view manager");
	JDatabaseParser *databaseParser = parser();
	if (databaseParser != nullptr)
		databaseParser->shutdown();
}
