#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSaveFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QThread>
#include <QTranslator>
#include <QUrl>
#include <QVariant>

#include <qqml.h>

#include <functional>
#include <cstdio>
#include <string_view>

#include "bridge/avatar_image_provider.h"
#include "bridge/decrypt_controller.h"
#include "bridge/viewer_controller.h"
#include "core/core_module.h"
#include "export/reportimageexporter.h"
#include "window/window_controller.h"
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
		{
			std::fprintf(stderr, "junuolog initialization failed: %s\n", qUtf8Printable(logError));
			qWarning("junuolog initialization failed: %s", qUtf8Printable(logError));
		}
		else if (qEnvironmentVariableIsSet("WECHATMSGDUMP_LOG_VERBOSE"))
		{
			std::fprintf(stderr, "log file: %s\n", qUtf8Printable(junuolog::CurrentFile()));
		}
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
		qmlRegisterType<JWindowController>("WeChatMsgDump", 1, 0, "WindowController");
		qmlRegisterType<JReportImageExporter>("WeChatMsgDump", 1, 0, "ReportImageExporter");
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
		bool analyticsEnabled = false;
		bool analyticsView = false;
		int analyticsScope = 2;
		int analyticsDays = 0;
		QStringList analyticsTalkers;
		QString analyticsJsonPath;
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
			else if (argument == "--analytics")
				analyticsEnabled = true;
			else if (argument == "--analytics-view")
				analyticsView = true;
			else if (argument == "--analytics-scope" && i + 1 < argc)
			{
				const QString value = QString::fromLocal8Bit(argv[++i]);
				analyticsScope = value == QStringLiteral("selected") ? 1 : 2;
			}
			else if (argument == "--analytics-talker" && i + 1 < argc)
				analyticsTalkers.append(QString::fromLocal8Bit(argv[++i]));
			else if (argument == "--analytics-days" && i + 1 < argc)
				analyticsDays = QString::fromLocal8Bit(argv[++i]).toInt();
			else if (argument == "--analytics-json" && i + 1 < argc)
				analyticsJsonPath = QString::fromLocal8Bit(argv[++i]);
		}
		JUNUOLOG_DEBUG_M(
		    "msgui",
		    "arguments: db='{}', waitReady={}, selfTest={}, openFirst={}, openIndex={}, search={}, contacts={}, contactIndex={}, person={}, screenshot='{}'",
		    databasePath, waitReady, selfTest, openFirst, openIndex, !searchKeyword.isEmpty(), contactsMode, contactIndex, !personName.isEmpty(),
		    screenshotPath);
		JCoreModule coreModule(applicationDirectory.absoluteFilePath(QStringLiteral("msgcore.dll")));
		if (coreModule.load())
			JUNUOLOG_INFO_M("msgui", "core module loaded: version='{}'", coreModule.version().toStdString());
		else
			JUNUOLOG_ERROR_M("msgui", "the core module failed to load: {}", coreModule.errorString().toStdString());
		JDecryptController decryptController(coreModule.decryptManager(), coreModule.version());
		JViewerController viewerController(coreModule.viewManager(), coreModule.viewPresenter());
		QQmlApplicationEngine engine;
		engine.addImageProvider(QStringLiteral("wmdavatar"), new JAvatarImageProvider());
		engine.rootContext()->setContextProperty(QStringLiteral("decrypt"), &decryptController);
		engine.rootContext()->setContextProperty(QStringLiteral("viewer"), &viewerController);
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
			pumpEvents(20000, [&viewerController]() { return !viewerController.databasePath().isEmpty(); });
			if (openIndex >= 0)
				QMetaObject::invokeMethod(root, "openConversationAt", Q_ARG(QVariant, openIndex));
			else
				QMetaObject::invokeMethod(root, "openFirstConversation");
			pumpEvents(8000, [root]() { return root->property("messageCount").toInt() > 0; });
		}
		if (analyticsEnabled && !databasePath.isEmpty())
		{
			QVariantMap request;
			pumpEvents(20000, [&viewerController]() { return !viewerController.databasePath().isEmpty(); });
			request.insert(QStringLiteral("scope"), analyticsScope);
			if (analyticsScope == 1)
			{
				QVariantList talkers;
				for (const QString &talker : analyticsTalkers)
					talkers.append(talker);
				request.insert(QStringLiteral("talkers"), talkers);
			}
			if (analyticsDays > 0)
				request.insert(QStringLiteral("fromTime"),
				    QDateTime::currentSecsSinceEpoch() - static_cast<qint64>(analyticsDays) * 86400);
			viewerController.buildAnalytics(request);
			pumpEvents(300000, [&viewerController]() { return !viewerController.analyticsBusy(); });
			if (viewerController.analyticsBusy())
			{
				viewerController.cancelAnalytics();
				pumpEvents(20000, [&viewerController]() { return !viewerController.analyticsBusy(); });
				std::fputs("analytics failed: the report timed out\n", stderr);
				JUNUOLOG_ERROR_M("msgui", "analytics failed: the report timed out");
				return 12;
			}
			if (!viewerController.analyticsError().isEmpty())
			{
				std::fprintf(stderr, "analytics failed: %s\n", qUtf8Printable(viewerController.analyticsError()));
				JUNUOLOG_ERROR_M("msgui", "analytics failed: {}", viewerController.analyticsError().toStdString());
				return 10;
			}
			const QByteArray json =
			    QJsonDocument(QJsonObject::fromVariantMap(viewerController.analyticsReport())).toJson(QJsonDocument::Indented);
			std::fputs(json.constData(), stdout);
			std::fflush(stdout);
			if (!analyticsJsonPath.isEmpty())
			{
				QSaveFile file(analyticsJsonPath);
				if (!file.open(QIODevice::WriteOnly))
				{
					JUNUOLOG_WARN_M("msgui", "failed to write the analytics report to '{}'", analyticsJsonPath.toStdString());
					return 11;
				}
				if (file.write(json) != json.size() || !file.commit())
				{
					file.cancelWriting();
					JUNUOLOG_WARN_M("msgui", "failed to commit the analytics report to '{}'", analyticsJsonPath.toStdString());
					return 11;
				}
			}
			return 0;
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
		if (analyticsView && !databasePath.isEmpty())
		{
			pumpEvents(20000, [&viewerController]() { return !viewerController.databasePath().isEmpty(); });
			QMetaObject::invokeMethod(
			    root, "showAnalyticsFromOutside", Q_ARG(QVariant, analyticsScope), Q_ARG(QVariant, analyticsDays),
			    Q_ARG(QVariant, QVariant(analyticsTalkers)));
			const bool expectsReport = analyticsScope == 2 || !analyticsTalkers.isEmpty();
			pumpEvents(expectsReport ? 180000 : 8000, [&viewerController]() {
				return !viewerController.analyticsBusy() && !viewerController.analyticsReport().isEmpty();
			});
			if (viewerController.analyticsBusy())
				viewerController.cancelAnalytics();
			pumpEvents(2000, {});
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
			QObject *decryptPage = root->findChild<QObject *>(QStringLiteral("decryptPage"));
			if (decryptPage == nullptr)
			{
				JUNUOLOG_ERROR_M("msgui", "self-test failed: the decrypt page is missing");
				return 13;
			}
			if (decryptPage->property("decryptController").value<QObject *>() != &decryptController)
			{
				JUNUOLOG_ERROR_M("msgui", "self-test failed: the decrypt controller is not connected to the decrypt page");
				return 14;
			}
			if (decryptPage->property("view").value<QObject *>() != &viewerController)
			{
				JUNUOLOG_ERROR_M("msgui", "self-test failed: the viewer controller is not connected to the decrypt page");
				return 15;
			}
			JUNUOLOG_INFO_M("msgui", "self-test passed");
			return 0;
		}
		if (!screenshotPath.isEmpty() && window != nullptr)
		{
			window->grabWindow();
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
