#pragma once

#include <QObject>
#include <QString>
#include <QThread>

#include <wrl/client.h>

#include "core_interface.h"

class JDecryptController : public QObject, public IJCoreObserver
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
	Q_PROPERTY(double progress READ progress NOTIFY stageChanged)
	Q_PROPERTY(QString stageText READ stageText NOTIFY stageChanged)

public:
	explicit JDecryptController(const ComPtr<IJWeChatDBDecryptManager> &manager, const QString &version, QObject *parent = nullptr);
	~JDecryptController() override;

	QString version() const;
	QString wxid() const;
	QString versionText() const;
	QString installPath() const;
	QString dataPath() const;
	qulonglong processId() const;
	bool environmentReady() const;
	bool busy() const;
	double progress() const;
	QString stageText() const;

	Q_INVOKABLE bool readWeChatProcess();
	Q_INVOKABLE bool startDecrypt();
	Q_INVOKABLE void cancelDecrypt();

	bool onCoreEvent(IJCoreEvent *event) override;

signals:
	void succeeded(const QString &outputPath, int done, int total);
	void failed(const QString &message);
	void environmentChanged();
	void busyChanged();
	void stageChanged();

private:
	void applyAccount(const AccountInfo &account);
	void applyStage(DecryptStage stage, StageSubType subType, int done, int total, const QString &message);
	void finishEnvironmentRead(bool detected);
	void finishStartDecrypt(bool started);
	void refreshBusyState();

	Microsoft::WRL::ComPtr<IJWeChatDBDecryptManager> m_manager;
	QThread m_taskThread;
	QObject *m_taskHost = nullptr;
	QString m_version;
	QString m_wxid;
	QString m_versionText;
	QString m_installPath;
	QString m_dataPath;
	qulonglong m_processId = 0;
	bool m_busy = false;
	double m_progress = 0.0;
	QString m_stageText;
};
