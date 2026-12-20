#include "view/parser/databaseparser.h"

#include "view/analytics/analyticsbuilder.h"
#include "view/codec/messagebodydecoder.h"
#include "view/common/messageclassifier.h"

JDatabaseParser::JDatabaseParser(JSqliteConnection *connection)
	: m_connection(connection)
{
}

JDatabaseParser::~JDatabaseParser() = default;

QString JDatabaseParser::displayName(const QString &userName, const QString &fallback) const
{
	return m_names.displayName(userName, fallback);
}

const QHash<QString, JViewContact> &JDatabaseParser::contactMap() const
{
	return m_names.contacts();
}

QString JDatabaseParser::selfUserName() const
{
	return m_selfUserName;
}

void JDatabaseParser::cancel()
{
	m_cancelled.store(true);
}

void JDatabaseParser::resetCancel()
{
	m_cancelled.store(false);
}

bool JDatabaseParser::isCancelled() const
{
	return m_cancelled.load() || m_shutdown.load();
}

void JDatabaseParser::shutdown()
{
	m_shutdown.store(true);
}

bool JDatabaseParser::buildAnalytics(const JViewAnalyticsRequest &request, const QList<JViewConversation> &conversations,
	JViewAnalyticsReport *report, QString *errorMessage)
{
	return JAnalyticsBuilder::build(*this, request, conversations, report, errorMessage);
}

JSqliteConnection &JDatabaseParser::connection()
{
	return *m_connection;
}

JNameDirectory &JDatabaseParser::names()
{
	return m_names;
}

void JDatabaseParser::setContacts(const QHash<QString, JViewContact> &contacts)
{
	m_names.setContacts(contacts);
}

void JDatabaseParser::setSelfUserName(const QString &userName)
{
	m_selfUserName = userName;
}

JViewMessage JDatabaseParser::makeMessage(std::uint32_t rawType, std::uint32_t rawSubType, const QString &payload,
	const QString &talker, const QString &senderUserName, bool isSelf, std::int64_t createTime, std::int64_t localId,
	std::int64_t serverId) const
{
	JViewMessage message;
	message.rawType = rawType;
	message.rawSubType = rawSubType;
	message.createTime = createTime;
	message.localId = localId;
	message.serverId = serverId;
	message.isSelf = isSelf;
	message.isGroup = JMessageClassifier::isGroupTalker(talker);
	JMessageBodyInput input;
	input.rawType = rawType;
	input.rawSubType = rawSubType;
	input.payload = payload;
	input.isGroup = message.isGroup;
	input.senderUserName = isSelf ? QString() : senderUserName;
	message.type = JMessageBodyDecoder::decode(input, &message.content);
	if (isSelf)
	{
		message.senderUserName = m_selfUserName.isEmpty() ? QStringLiteral("self") : m_selfUserName;
		message.senderName = QStringLiteral("我");
	}
	else
	{
		message.senderUserName = senderUserName.isEmpty() ? talker : senderUserName;
		message.senderName = displayName(message.senderUserName, message.senderUserName);
	}
	return message;
}
