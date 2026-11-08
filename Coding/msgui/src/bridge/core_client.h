#pragma once

#include <QObject>
#include <QString>

#include <wrl/client.h>

#include "core_interface.h"

class JCoreClient : public QObject, public IJCoreObserver
{
	Q_OBJECT
	Q_PROPERTY(QString version READ version CONSTANT)

public:
	explicit JCoreClient(QObject *parent = nullptr);
	~JCoreClient() override;

	QString version() const;

	Q_INVOKABLE bool startReadWeChatProcess();

	bool onCoreEvent(IJCoreEvent *event) override;

signals:
	void eventReceived(QString summary);

private:
	Microsoft::WRL::ComPtr<IJCoreApplication> m_application;
	Microsoft::WRL::ComPtr<IJWeChatDBDecryptManager> m_manager;
	QString m_version;
};
