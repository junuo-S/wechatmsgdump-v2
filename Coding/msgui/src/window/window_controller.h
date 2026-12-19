#pragma once

#include <QObject>
#include <QPointer>
#include <QWindow>

class JWindowController : public QObject
{
	Q_OBJECT
	Q_PROPERTY(QWindow *window READ window WRITE setWindow NOTIFY windowChanged)

public:
	explicit JWindowController(QObject *parent = nullptr);

	QWindow *window() const;
	void setWindow(QWindow *window);

	Q_INVOKABLE void minimize();
	Q_INVOKABLE void toggleMaximize();

signals:
	void windowChanged();

private:
	QPointer<QWindow> m_window;
};
