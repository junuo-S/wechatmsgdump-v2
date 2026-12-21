#pragma once

#include <combaseapi.h>
#include <wrl/client.h>

#include <QByteArray>
#include <QList>
#include <QSet>
#include <QString>

#include "core_events.h"
#include "core_types.h"

using Microsoft::WRL::ComPtr;

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a01")) IJUnknown : public IUnknown{};

interface IJCoreObserver;

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a05")) IJCoreSubject : public IJUnknown
{
	virtual void attachObserver(IJCoreObserver * observer) = 0;
	virtual void detachObserver(IJCoreObserver * observer) = 0;
};

interface IJCoreObserver
{
	virtual ~IJCoreObserver()
	{
	}

	virtual bool onCoreEvent(IJCoreEvent * event) = 0;
};

using JViewConversationList = QList<JViewConversation>;
using JViewContactList = QList<JViewContact>;
using JViewMessageList = QList<JViewMessage>;

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a04")) IJWeChatDBDecryptManager : public IJCoreSubject
{
	virtual bool startReadWeChatProcess() = 0;
	virtual bool startDecryptDataBase(const DecryptOptions &options) = 0;
	virtual bool isRunning() = 0;
	virtual void cancel() = 0;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a06")) IJWeChatDBViewManager : public IJUnknown
{
	virtual bool locateDatabase(const QString &wxidHint, const QString &resultPathHint, JViewLocation *location) = 0;
	virtual bool openDatabase(const QString &path, JViewDatabaseInfo *info, QString *errorMessage) = 0;
	virtual void closeDatabase() = 0;
	virtual bool isOpen() = 0;
	virtual bool getConversations(JViewConversationList *items, QString *errorMessage) = 0;
	virtual bool getContacts(JViewContactList *items, QString *errorMessage) = 0;
	virtual bool getGroupMembers(const QString &room, QList<JViewGroupMember> *items, QString *errorMessage) = 0;
	virtual bool loadMessages(const QString &talker, const JViewMessageQuery &query, JViewMessageList *items, JViewMessagePage *page, QString *error) = 0;
	virtual bool loadMessagesAround(const QString &chat, std::int64_t time, std::int64_t local, std::int32_t span, JViewMessageList *out, QString *error) = 0;
	virtual bool countMessages(const QString &talker, std::int32_t *count, QString *errorMessage) = 0;
	virtual bool searchMessages(const QString &keyword, const QString &talker, std::int32_t limit, QList<JViewSearchHit> *items, QString *errorMessage) = 0;
	virtual bool loadStats(JViewStats *stats, QString *errorMessage) = 0;
	virtual bool buildAnalytics(const JViewAnalyticsRequest &request, const JViewConversationList &chats, JViewAnalyticsReport *report, QString *error) = 0;
	virtual bool loadAvatar(const QString &userName, QByteArray *imageBytes, QString *errorMessage) = 0;
	virtual QString getSelfUserName() = 0;
	virtual void cancel() = 0;
	virtual void shutdown() = 0;
};

constexpr std::int32_t JViewAllContactCategories = -1;

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a07")) IJViewPresenter : public IJUnknown
{
	virtual QList<JViewContactRow> buildContactRows(const JViewContactList &all, const QString &query, std::int32_t filter, const QSet<QString> &collapsed) = 0;
	virtual QList<JViewContactCategoryStat> summarizeContacts(const QList<JViewContact> &contacts) = 0;
	virtual JViewPersonInfo describePerson(const QString &userName, const JViewContact &contact, const QString &fallback, bool isSelf, bool hasHistory) = 0;
	virtual QString makeGroupKey(JContactCategory category, bool hasChatHistory) = 0;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a03")) IJCoreApplication : public IJUnknown
{
	virtual const char *getVersion() = 0;
	virtual IJWeChatDBDecryptManager *getDecryptManager() = 0;
	virtual IJWeChatDBViewManager *getViewManager() = 0;
	virtual IJViewPresenter *getViewPresenter() = 0;
};

interface __declspec(uuid("6f0a3b21-6d5c-4c1e-9c2a-3b4d5e6f7a02")) IJCoreEntry : public IJUnknown
{
	virtual IJCoreApplication *getCoreApplication() = 0;
};
