#include "window_controller.h"

JWindowController::JWindowController(QObject *parent)
	: QObject(parent)
{
}

QWindow *JWindowController::window() const
{
	return m_window;
}

void JWindowController::setWindow(QWindow *window)
{
	if (m_window == window)
		return;
	m_window = window;
	emit windowChanged();
}

void JWindowController::minimize()
{
	if (m_window == nullptr)
		return;
	const Qt::WindowStates states = m_window->windowStates();
	if (!states.testFlag(Qt::WindowMinimized))
		m_window->setWindowStates(states | Qt::WindowMinimized);
	if (!m_window->isVisible())
		m_window->setVisible(true);
}

void JWindowController::toggleMaximize()
{
	if (m_window == nullptr)
		return;
	if (m_window->windowStates().testFlag(Qt::WindowMaximized))
		m_window->showNormal();
	else
		m_window->showMaximized();
}
