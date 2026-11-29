#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTranslator>
#include <QUrl>

#include <qqml.h>

#include <string_view>

#include "bridge/core_client.h"

static int RunApplication(int argc, char **argv)
{
	try
	{
		QGuiApplication application(argc, argv);
		application.setQuitOnLastWindowClosed(true);
		application.setWindowIcon(QIcon(QStringLiteral("qrc:/icons/wechat.ico")));
		QTranslator translator;
		const QString translationDirectory = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../translation"));
		const bool translated = translator.load(QLocale(), QStringLiteral("msgui"), QStringLiteral("_"), translationDirectory);
		const bool fallbackTranslated = translated || translator.load(QDir(translationDirectory).absoluteFilePath(QStringLiteral("msgui_zh_CN.qm")));
		if (fallbackTranslated)
			application.installTranslator(&translator);
		qmlRegisterType<JCoreClient>("WeChatMsgDump", 1, 0, "CoreClient");
		QQmlApplicationEngine engine;
		engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
		if (engine.rootObjects().isEmpty())
			return 3;
		QQuickWindow *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
		if (window)
			QObject::connect(window, &QQuickWindow::closing, &application, [&application](QQuickCloseEvent *) { application.quit(); });
		for (int i = 1; i < argc; ++i)
		{
			if (std::string_view(argv[i]) == "--screenshot" && i + 1 < argc && window)
				return window->grabWindow().save(QString::fromLocal8Bit(argv[i + 1])) ? 0 : 7;
			if (std::string_view(argv[i]) == "--self-test")
			{
				QObject *root = engine.rootObjects().constFirst();
				return root->property("coreVersion").toString().isEmpty() ? 4 : 0;
			}
		}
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
