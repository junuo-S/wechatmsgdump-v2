#include <QtTest>

#include <QSignalSpy>
#include <QWindow>

#include <QtCore/qt_windows.h>

#include <memory>

#include "window/window_controller.h"

namespace
{
constexpr int kWindowWidth = 360;
constexpr int kWindowHeight = 260;

std::unique_ptr<QWindow> makeShownWindow()
{
	auto window = std::make_unique<QWindow>();
	window->setFlags(Qt::Window | Qt::FramelessWindowHint);
	window->resize(kWindowWidth, kWindowHeight);
	window->show();
	return window;
}

bool waitForVisibility(const QWindow *window, QWindow::Visibility visibility)
{
	return QTest::qWaitFor([window, visibility] { return window->visibility() == visibility; });
}

void restoreFromTaskbar(QWindow *window)
{
	ShowWindow(reinterpret_cast<HWND>(window->winId()), SW_RESTORE);
}
}

class WindowControllerTest : public QObject
{
	Q_OBJECT

private slots:
	void ignoresMissingWindow();
	void tracksWindowAssignment();
	void toleratesDestroyedWindow();
	void toggleMaximizeRoundTrip();
	void windowedWindowRestoresWindowed();
	void maximizedWindowRestoresMaximized();
	void repeatedMinimizeKeepsMaximizedRestore();
};

void WindowControllerTest::ignoresMissingWindow()
{
	JWindowController controller;
	QSignalSpy changed(&controller, &JWindowController::windowChanged);
	controller.minimize();
	controller.toggleMaximize();
	QVERIFY(controller.window() == nullptr);
	QCOMPARE(changed.count(), 0);
}

void WindowControllerTest::tracksWindowAssignment()
{
	QWindow first;
	QWindow second;
	JWindowController controller;
	QSignalSpy changed(&controller, &JWindowController::windowChanged);
	controller.setWindow(&first);
	QCOMPARE(controller.window(), &first);
	QCOMPARE(changed.count(), 1);
	controller.setWindow(&first);
	QCOMPARE(changed.count(), 1);
	controller.setWindow(&second);
	QCOMPARE(controller.window(), &second);
	QCOMPARE(changed.count(), 2);
	controller.setWindow(nullptr);
	QVERIFY(controller.window() == nullptr);
	QCOMPARE(changed.count(), 3);
}

void WindowControllerTest::toleratesDestroyedWindow()
{
	JWindowController controller;
	auto *window = new QWindow;
	controller.setWindow(window);
	delete window;
	QVERIFY(controller.window() == nullptr);
	controller.minimize();
	controller.toggleMaximize();
}

void WindowControllerTest::toggleMaximizeRoundTrip()
{
	const auto window = makeShownWindow();
	QVERIFY(QTest::qWaitForWindowExposed(window.get()));
	QCOMPARE(window->visibility(), QWindow::Windowed);
	JWindowController controller;
	controller.setWindow(window.get());
	controller.toggleMaximize();
	QVERIFY(waitForVisibility(window.get(), QWindow::Maximized));
	QVERIFY(window->windowStates().testFlag(Qt::WindowMaximized));
	controller.toggleMaximize();
	QVERIFY(waitForVisibility(window.get(), QWindow::Windowed));
	QVERIFY(!window->windowStates().testFlag(Qt::WindowMaximized));
}

void WindowControllerTest::windowedWindowRestoresWindowed()
{
	const auto window = makeShownWindow();
	QVERIFY(QTest::qWaitForWindowExposed(window.get()));
	JWindowController controller;
	controller.setWindow(window.get());
	controller.minimize();
	QVERIFY(waitForVisibility(window.get(), QWindow::Minimized));
	QVERIFY(window->windowStates().testFlag(Qt::WindowMinimized));
	QVERIFY(!window->windowStates().testFlag(Qt::WindowMaximized));
	restoreFromTaskbar(window.get());
	QVERIFY(waitForVisibility(window.get(), QWindow::Windowed));
	QVERIFY(!window->windowStates().testFlag(Qt::WindowMinimized));
}

void WindowControllerTest::maximizedWindowRestoresMaximized()
{
	const auto window = makeShownWindow();
	QVERIFY(QTest::qWaitForWindowExposed(window.get()));
	JWindowController controller;
	controller.setWindow(window.get());
	controller.toggleMaximize();
	QVERIFY(waitForVisibility(window.get(), QWindow::Maximized));
	controller.minimize();
	QVERIFY(waitForVisibility(window.get(), QWindow::Minimized));
	QVERIFY(window->windowStates().testFlag(Qt::WindowMinimized));
	QVERIFY(window->windowStates().testFlag(Qt::WindowMaximized));
	restoreFromTaskbar(window.get());
	QVERIFY(waitForVisibility(window.get(), QWindow::Maximized));
	QCOMPARE(window->windowState(), Qt::WindowMaximized);
	QVERIFY(window->windowStates().testFlag(Qt::WindowMaximized));
	QVERIFY(!window->windowStates().testFlag(Qt::WindowMinimized));
}

void WindowControllerTest::repeatedMinimizeKeepsMaximizedRestore()
{
	const auto window = makeShownWindow();
	QVERIFY(QTest::qWaitForWindowExposed(window.get()));
	JWindowController controller;
	controller.setWindow(window.get());
	controller.toggleMaximize();
	QVERIFY(waitForVisibility(window.get(), QWindow::Maximized));
	controller.minimize();
	QVERIFY(waitForVisibility(window.get(), QWindow::Minimized));
	controller.minimize();
	QCOMPARE(window->windowStates(), Qt::WindowStates(Qt::WindowMaximized | Qt::WindowMinimized));
	QCOMPARE(window->visibility(), QWindow::Minimized);
	restoreFromTaskbar(window.get());
	QVERIFY(waitForVisibility(window.get(), QWindow::Maximized));
}

QTEST_MAIN(WindowControllerTest)
#include "window_controller_test.moc"
