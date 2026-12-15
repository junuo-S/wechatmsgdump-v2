#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QThread>
#include <QTranslator>
#include <QUrl>
#include <QVariant>

#include <qqml.h>

#include <functional>
#include <string_view>

#include "bridge/avatar_image_provider.h"
#include "bridge/core_client.h"
#include "bridge/view_client.h"
#include "junuolog/junuolog.h"

static junuolog::Level LogLevelFromEnvironment()
{
	junuolog::Level level =
#ifdef NDEBUG
		junuolog::Level::Info;
#else
		junuolog::Level::Debug;
#endif
	const QString value = QString::fromUtf8(qgetenv("WECHATMSGDUMP_LOG_LEVEL")).trimmed();
	if (!value.isEmpty())
		junuolog::ParseLevel(value, &level);
	return level;
}

static QString LogDirectory()
{
	QString root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
	if (root.isEmpty())
		root = QDir::currentPath();
	return QDir(root).absoluteFilePath(QStringLiteral("logs"));
}

static int RunApplication(int argc, char **argv)
{
	try
	{
		QGuiApplication application(argc, argv);
		application.setApplicationName(QStringLiteral("wechatmsgdump"));
		application.setQuitOnLastWindowClosed(true);
		junuolog::JOptions logOptions;
		logOptions.directory = LogDirectory();
		logOptions.level = LogLevelFromEnvironment();
		QString logError;
		if (!junuolog::Init(logOptions, &logError))
			qWarning("junuolog initialization failed: %s", qUtf8Printable(logError));
		struct JLogSessionGuard
		{
			~JLogSessionGuard()
			{
				junuolog::Shutdown();
			}
		} logSessionGuard;
		JUNUOLOG_INFO_M("msgui", "UI starting: pid={}, qt={}, executable={}, appData={}, log={}", QCoreApplication::applicationPid(), qVersion(),
		                QCoreApplication::applicationFilePath(), QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation),
		                junuolog::CurrentFile());
		QQuickStyle::setStyle(QStringLiteral("Basic"));
		QTranslator translator;
		const QDir applicationDirectory(QCoreApplication::applicationDirPath());
		const QStringList translationDirectories = {
			applicationDirectory.absoluteFilePath(QStringLiteral("translation")),
			applicationDirectory.absoluteFilePath(QStringLiteral("../translation"))};
		bool translated = false;
		for (const QString &translationDirectory : translationDirectories)
		{
			if (translator.load(QLocale(), QStringLiteral("msgui"), QStringLiteral("_"), translationDirectory))
			{
				translated = true;
				break;
			}
		}
		for (const QString &translationDirectory : translationDirectories)
		{
			if (translated)
				break;
			translated = translator.load(QDir(translationDirectory).absoluteFilePath(QStringLiteral("msgui_zh_CN.qm")));
		}
		if (translated)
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
		bool searchCurrent = false;
		bool openDetails = false;
		bool contactsMode = false;
		int contactIndex = -1;
		QString personName;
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
			else if (argument == "--search-current")
				searchCurrent = true;
			else if (argument == "--details")
				openDetails = true;
			else if (argument == "--contacts")
				contactsMode = true;
			else if (argument == "--contact-index" && i + 1 < argc)
				contactIndex = QString::fromLocal8Bit(argv[++i]).toInt();
			else if (argument == "--person" && i + 1 < argc)
				personName = QString::fromLocal8Bit(argv[++i]);
			else if (argument == "--self-test")
				selfTest = true;
		}
		JUNUOLOG_DEBUG_M(
		    "msgui",
		    "arguments: db='{}', waitReady={}, selfTest={}, openFirst={}, openIndex={}, search={}, contacts={}, contactIndex={}, person={}, screenshot='{}'",
		    databasePath, waitReady, selfTest, openFirst, openIndex, !searchKeyword.isEmpty(), contactsMode, contactIndex, !personName.isEmpty(),
		    screenshotPath);
		engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
		JUNUOLOG_DEBUG_M("msgui", "QML loaded: rootObjects={}", static_cast<int>(engine.rootObjects().size()));
		if (engine.rootObjects().isEmpty())
		{
			JUNUOLOG_ERROR_M("msgui", "the QML root object was not created");
			return 3;
		}
		QObject *root = engine.rootObjects().constFirst();
		QQuickWindow *window = qobject_cast<QQuickWindow *>(root);
		if (!databasePath.isEmpty())
			QMetaObject::invokeMethod(root, "openDatabasePath", Q_ARG(QVariant, databasePath));
		const auto pumpEvents = [&application](int timeoutMs, const std::function<bool()> &done)
		{
			QElapsedTimer timer;
			timer.start();
			while (timer.elapsed() < timeoutMs)
			{
				application.processEvents(QEventLoop::AllEvents, 50);
				if (done && done())
					break;
				QThread::msleep(50);
			}
		};
		if (waitReady && !databasePath.isEmpty())
			pumpEvents(20000, [root]() { return root->property("viewerState").toString() == QStringLiteral("ready"); });
		if ((openFirst || openIndex >= 0) && !databasePath.isEmpty())
		{
			if (openIndex >= 0)
				QMetaObject::invokeMethod(root, "openConversationAt", Q_ARG(QVariant, openIndex));
			else
				QMetaObject::invokeMethod(root, "openFirstConversation");
			pumpEvents(8000, [root]() { return root->property("messageCount").toInt() > 0; });
		}
		if (!searchKeyword.isEmpty() && !databasePath.isEmpty())
		{
			QMetaObject::invokeMethod(root, "searchFromOutside", Q_ARG(QVariant, searchKeyword), Q_ARG(QVariant, searchCurrent));
			pumpEvents(2500, {});
		}
		if (openDetails && !databasePath.isEmpty())
		{
			QMetaObject::invokeMethod(root, "openDetailsFromOutside");
			pumpEvents(5000, [root]() { return root->property("memberCount").toInt() > 0; });
		}
		if ((contactsMode || contactIndex >= 0) && !databasePath.isEmpty())
		{
			QMetaObject::invokeMethod(root, "showContactsFromOutside");
			if (contactIndex >= 0)
				QMetaObject::invokeMethod(root, "openContactAtFromOutside", Q_ARG(QVariant, contactIndex));
			pumpEvents(2000, {});
		}
		if (!personName.isEmpty() && !databasePath.isEmpty())
		{
			QMetaObject::invokeMethod(root, "openPersonCardFromOutside", Q_ARG(QVariant, personName), Q_ARG(QVariant, QString()));
			pumpEvents(1000, {});
		}
		if (!screenshotPath.isEmpty())
			pumpEvents(5000, [root]() { return root->property("viewerState").toString() != QStringLiteral("probing"); });
		if (selfTest)
		{
			if (root->property("coreVersion").toString().isEmpty())
			{
				JUNUOLOG_ERROR_M("msgui", "self-test failed: the core version is empty");
				return 4;
			}
			if (root->property("viewerRegistered").toBool() == false)
			{
				JUNUOLOG_ERROR_M("msgui", "self-test failed: the viewer is not registered");
				return 5;
			}
			JUNUOLOG_INFO_M("msgui", "self-test passed");
			return 0;
		}
		if (!screenshotPath.isEmpty() && window != nullptr)
		{
			const bool saved = window->grabWindow().save(screenshotPath);
			if (!saved)
				JUNUOLOG_WARN_M("msgui", "failed to save the screenshot to '{}'", screenshotPath);
			return saved ? 0 : 7;
		}
		const int exitCode = application.exec();
		JUNUOLOG_INFO_M("msgui", "event loop finished: exitCode={}", exitCode);
		return exitCode;
	}
	catch (...)
	{
		JUNUOLOG_ERROR_M("msgui", "unhandled C++ exception in the UI entry");
		return 8;
	}
}

#if defined(_WIN32)
#	define WMD_UI_EXPORT extern "C" __declspec(dllexport)
#else
#	define WMD_UI_EXPORT extern "C" __attribute__((visibility("default")))
#endif

WMD_UI_EXPORT int MsgMainExec(int argc, char **argv)
{
#if defined(_MSC_VER)
	__try
	{
		return RunApplication(argc, argv);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		junuolog::Write(junuolog::Level::Critical, "msgui", __FILE__, __func__, __LINE__, "structured exception in the UI entry");
		return 9;
	}
#else
	return RunApplication(argc, argv);
#endif
}
