#pragma once

#include <QObject>
#include <QString>

#include <wrl/client.h>

#include "core_interface.h"

class JCoreClient : public QObject, public IJCoreObserver
{
	Q_OBJECT
	Q_PROPERTY(QString version READ version CONSTANT)
	Q_PROPERTY(QString wxid READ wxid NOTIFY environmentChanged)
	Q_PROPERTY(QString versionText READ versionText NOTIFY environmentChanged)
	Q_PROPERTY(QString installPath READ installPath NOTIFY environmentChanged)
	Q_PROPERTY(QString dataPath READ dataPath NOTIFY environmentChanged)
	Q_PROPERTY(qulonglong processId READ processId NOTIFY environmentChanged)
	Q_PROPERTY(bool environmentReady READ environmentReady NOTIFY environmentChanged)
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
	explicit JCoreClient(QObject *parent = nullptr);
	~JCoreClient() override;

	QString version() const;
	QString wxid() const;
	QString versionText() const;
	QString installPath() const;
	QString dataPath() const;
	qulonglong processId() const;
	bool environmentReady() const;
	bool busy() const;

	Q_INVOKABLE bool readWeChatProcess();
	Q_INVOKABLE bool startDecrypt();

	bool onCoreEvent(IJCoreEvent *event) override;

signals:
	void eventReceived(QString summary);
	void environmentChanged();
	void busyChanged();

private:
	void applyAccount(const AccountInfo &account);

	Microsoft::WRL::ComPtr<IJCoreApplication> m_application;
	Microsoft::WRL::ComPtr<IJWeChatDBDecryptManager> m_manager;
	QString m_version;
	QString m_wxid;
	QString m_versionText;
	QString m_installPath;
	QString m_dataPath;
	qulonglong m_processId = 0;
	bool m_busy = false;
};
