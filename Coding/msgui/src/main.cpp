#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QThread>
#include <QTranslator>
#include <QUrl>
#include <QVariant>

#include <qqml.h>

#include <string_view>

#include "bridge/avatar_image_provider.h"
#include "bridge/core_client.h"
#include "bridge/view_client.h"

static int RunApplication(int argc, char **argv)
{
	try
	{
		QGuiApplication application(argc, argv);
		application.setQuitOnLastWindowClosed(true);
		QQuickStyle::setStyle(QStringLiteral("Basic"));
		QTranslator translator;
		const QString translationDirectory = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../translation"));
		const bool translated = translator.load(QLocale(), QStringLiteral("msgui"), QStringLiteral("_"), translationDirectory);
		const bool fallbackTranslated = translated || translator.load(QDir(translationDirectory).absoluteFilePath(QStringLiteral("msgui_zh_CN.qm")));
		if (fallbackTranslated)
			application.installTranslator(&translator);
		qmlRegisterType<JCoreClient>("WeChatMsgDump", 1, 0, "CoreClient");
		qmlRegisterType<JViewClient>("WeChatMsgDump", 1, 0, "ViewClient");
		QQmlApplicationEngine engine;
		engine.addImageProvider(QStringLiteral("wmdavatar"), new JAvatarImageProvider());
		QString databasePath;
		QString screenshotPath;
		bool waitReady = false;
		bool selfTest = false;
		bool openFirst = false;
		int openIndex = -1;
		QString searchKeyword;
		for (int i = 1; i < argc; ++i)
		{
			const std::string_view argument(argv[i]);
			if (argument == "--screenshot" && i + 1 < argc)
				screenshotPath = QString::fromLocal8Bit(argv[++i]);
			else if (argument == "--db" && i + 1 < argc)
				databasePath = QString::fromLocal8Bit(argv[++i]);
			else if (argument == "--wait-ready")
				waitReady = true;
			else if (argument == "--open-first")
				openFirst = true;
			else if (argument == "--open-index" && i + 1 < argc)
				openIndex = QString::fromLocal8Bit(argv[++i]).toInt();
			else if (argument == "--search" && i + 1 < argc)
				searchKeyword = QString::fromLocal8Bit(argv[++i]);
			else if (argument == "--self-test")
				selfTest = true;
		}
		engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
		if (engine.rootObjects().isEmpty())
			return 3;
		QObject *root = engine.rootObjects().constFirst();
		QQuickWindow *window = qobject_cast<QQuickWindow *>(root);
		if (!databasePath.isEmpty())
			QMetaObject::invokeMethod(root, "openDatabasePath", Q_ARG(QVariant, databasePath));
		if (waitReady && !databasePath.isEmpty())
		{
			QElapsedTimer timer;
			timer.start();
			while (timer.elapsed() < 20000)
			{
				application.processEvents(QEventLoop::AllEvents, 50);
				if (root->property("viewerState").toString() == QStringLiteral("ready"))
					break;
				QThread::msleep(50);
			}
		}
		if ((openFirst || openIndex >= 0) && !databasePath.isEmpty())
		{
			if (openIndex >= 0)
				QMetaObject::invokeMethod(root, "openConversationAt", Q_ARG(QVariant, openIndex));
			else
				QMetaObject::invokeMethod(root, "openFirstConversation");
			QElapsedTimer messageTimer;
			messageTimer.start();
			while (messageTimer.elapsed() < 8000)
			{
				application.processEvents(QEventLoop::AllEvents, 50);
				if (root->property("messageCount").toInt() > 0)
					break;
				QThread::msleep(50);
			}
		}
		if (!searchKeyword.isEmpty() && !databasePath.isEmpty())
		{
			QMetaObject::invokeMethod(root, "searchFromOutside", Q_ARG(QVariant, searchKeyword));
			QElapsedTimer searchTimer;
			searchTimer.start();
			while (searchTimer.elapsed() < 2500)
			{
				application.processEvents(QEventLoop::AllEvents, 50);
				QThread::msleep(50);
			}
		}
		if (!screenshotPath.isEmpty())
		{
			QElapsedTimer probeTimer;
			probeTimer.start();
			while (probeTimer.elapsed() < 5000)
			{
				application.processEvents(QEventLoop::AllEvents, 50);
				if (root->property("viewerState").toString() != QStringLiteral("probing"))
					break;
				QThread::msleep(50);
			}
		}
		if (selfTest)
		{
			if (root->property("coreVersion").toString().isEmpty())
				return 4;
			if (root->property("viewerRegistered").toBool() == false)
				return 5;
			return 0;
		}
		if (!screenshotPath.isEmpty() && window != nullptr)
			return window->grabWindow().save(screenshotPath) ? 0 : 7;
		return application.exec();
	}
	catch (...)
	{
		return 8;
	}
}

extern "C" __declspec(dllexport) int MsgMainExec(int argc, char **argv)
{
	__try
	{
		return RunApplication(argc, argv);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 9;
	}
}
