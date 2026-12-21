#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>

#include <wrl/client.h>

#include "core_interface.h"

class QTimer;

class JViewerController : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QString state READ state NOTIFY stateChanged)
	Q_PROPERTY(bool detected READ detected NOTIFY detectedChanged)
	Q_PROPERTY(QString detectedPath READ detectedPath NOTIFY detectedChanged)
	Q_PROPERTY(QString detectedSource READ detectedSource NOTIFY detectedChanged)
	Q_PROPERTY(QString databasePath READ databasePath NOTIFY databaseChanged)
	Q_PROPERTY(QString versionLabel READ versionLabel NOTIFY databaseChanged)
	Q_PROPERTY(QString selfName READ selfName NOTIFY databaseChanged)
	Q_PROPERTY(QString selfTalker READ selfTalker NOTIFY databaseChanged)
	Q_PROPERTY(QVariantList conversations READ conversations NOTIFY conversationsChanged)
	Q_PROPERTY(QVariantList contacts READ contacts NOTIFY contactsChanged)
	Q_PROPERTY(QVariantList contactSummary READ contactSummary NOTIFY contactsChanged)
	Q_PROPERTY(int contactRevision READ contactRevision NOTIFY contactRevisionChanged)
	Q_PROPERTY(QVariantList members READ members NOTIFY membersChanged)
	Q_PROPERTY(QVariantList messages READ messages NOTIFY messagesChanged)
	Q_PROPERTY(QString currentTalker READ currentTalker NOTIFY conversationChanged)
	Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY conversationChanged)
	Q_PROPERTY(int currentKind READ currentKind NOTIFY conversationChanged)
	Q_PROPERTY(int messageCount READ messageCount NOTIFY messageCountChanged)
	Q_PROPERTY(bool hasOlder READ hasOlder NOTIFY hasOlderChanged)
	Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
	Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchChanged)
	Q_PROPERTY(bool searching READ searching NOTIFY searchChanged)
	Q_PROPERTY(QString errorText READ errorText NOTIFY errorChanged)
	Q_PROPERTY(int avatarRevision READ avatarRevision NOTIFY avatarRevisionChanged)
	Q_PROPERTY(qint64 focusLocalId READ focusLocalId NOTIFY focusChanged)
	Q_PROPERTY(bool analyticsBusy READ analyticsBusy NOTIFY analyticsChanged)
	Q_PROPERTY(QVariantMap analyticsReport READ analyticsReport NOTIFY analyticsChanged)
	Q_PROPERTY(QString analyticsError READ analyticsError NOTIFY analyticsChanged)

public:
	explicit JViewerController(const ComPtr<IJWeChatDBViewManager> &manager, const ComPtr<IJViewPresenter> &presenter, QObject *parent = nullptr);
	~JViewerController() override;

	QString state() const;
	bool detected() const;
	QString detectedPath() const;
	QString detectedSource() const;
	QString databasePath() const;
	QString versionLabel() const;
	QString selfName() const;
	QString selfTalker() const;
	QVariantList conversations() const;
	QVariantList contacts() const;
	QVariantList contactSummary() const;
	int contactRevision() const;
	QVariantList members() const;
	QVariantList messages() const;
	QString currentTalker() const;
	QString currentTitle() const;
	int currentKind() const;
	int messageCount() const;
	bool hasOlder() const;
	bool loading() const;
	QVariantList searchResults() const;
	bool searching() const;
	QString errorText() const;
	int avatarRevision() const;
	qint64 focusLocalId() const;
	bool analyticsBusy() const;
	QVariantMap analyticsReport() const;
	QString analyticsError() const;

	Q_INVOKABLE void probeExisting(const QString &wxidHint);
	Q_INVOKABLE bool openDatabase(const QString &path);
	Q_INVOKABLE void closeDatabase();
	Q_INVOKABLE void selectConversation(const QString &talker);
	Q_INVOKABLE void loadOlder();
	Q_INVOKABLE void loadAround(qint64 createTime, qint64 localId);
	Q_INVOKABLE void consumeFocus();
	Q_INVOKABLE void search(const QString &keyword, const QString &talker);
	Q_INVOKABLE void clearSearch();
	Q_INVOKABLE void requestAvatar(const QString &userName);
	Q_INVOKABLE void loadMembers(const QString &room);
	Q_INVOKABLE void buildAnalytics(const QVariantMap &request);
	Q_INVOKABLE void cancelAnalytics();
	Q_INVOKABLE QVariantList contactRows(const QString &query, int categoryFilter) const;
	Q_INVOKABLE QVariantMap personInfo(const QString &userName, const QString &fallbackName) const;
	Q_INVOKABLE void toggleContactGroup(const QString &groupKey);

signals:
	void stateChanged();
	void detectedChanged();
	void databaseChanged();
	void conversationsChanged();
	void contactsChanged();
	void contactRevisionChanged();
	void membersChanged();
	void messagesChanged();
	void messagesPrepended(int count);
	void conversationChanged();
	void messageCountChanged();
	void hasOlderChanged();
	void loadingChanged();
	void searchChanged();
	void errorChanged();
	void avatarLoaded(const QString &userName);
	void avatarRevisionChanged();
	void focusChanged();
	void analyticsChanged();

private:
	void post(const std::function<void()> &task);
	void setState(const QString &state);
	void setError(const QString &message);
	void setMessageCount(int count);
	void setHasOlder(bool hasOlder);
	void setFocusLocalId(qint64 localId);
	void reportTaskFailure(const QString &message);
	void resetConversation();
	JViewContact contactFor(const QString &userName) const;
	QVariantMap conversationFor(const QString &talker) const;

	Microsoft::WRL::ComPtr<IJWeChatDBViewManager> m_manager;
	Microsoft::WRL::ComPtr<IJViewPresenter> m_presenter;
	QThread m_taskThread;
	QObject *m_taskHost = nullptr;
	QString m_state;
	bool m_detected = false;
	QString m_detectedPath;
	QString m_detectedSource;
	QString m_databasePath;
	QString m_versionLabel;
	QString m_selfName;
	QString m_selfTalker;
	QVariantList m_conversations;
	QList<JViewConversation> m_conversationItems;
	QVariantList m_contacts;
	QVariantList m_contactSummary;
	QList<JViewContact> m_contactItems;
	QSet<QString> m_collapsedContactGroups;
	int m_contactRevision = 0;
	QVariantList m_members;
	QVariantList m_messages;
	QString m_currentTalker;
	QString m_currentTitle;
	int m_currentKind = 0;
	int m_messageCount = 0;
	bool m_hasOlder = false;
	bool m_loading = false;
	quint64 m_loadingToken = 0;
	QVariantList m_searchResults;
	bool m_searching = false;
	quint64 m_searchToken = 0;
	QString m_errorText;
	qint64 m_firstTime = 0;
	qint64 m_firstLocalId = 0;
	QSet<QString> m_avatarRequested;
	int m_avatarRevision = 0;
	qint64 m_focusLocalId = 0;
	QVariantMap m_analyticsReport;
	QString m_analyticsError;
	bool m_analyticsBusy = false;
	std::atomic<quint64> m_analyticsGeneration{0};
	std::shared_ptr<std::atomic<bool>> m_analyticsCancel;
	QTimer *m_avatarTimer = nullptr;
	std::atomic<quint64> m_generation{0};
	std::atomic<bool> m_shuttingDown{false};
};
