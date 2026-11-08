#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>
#include <QVariant>

#include <qqml.h>

#include <string_view>

#include "bridge/core_client.h"

extern "C" __declspec(dllexport) int MsgMainExec(int argc, char **argv)
{
	QGuiApplication application(argc, argv);
	qmlRegisterType<JCoreClient>("WeChatMsgDump", 1, 0, "CoreClient");
	QQmlApplicationEngine engine;
	engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
	if (engine.rootObjects().isEmpty())
		return 3;
	for (int i = 1; i < argc; ++i)
	{
		if (std::string_view(argv[i]) == "--self-test")
		{
			QObject *root = engine.rootObjects().constFirst();
			return root->property("coreVersion").toString().isEmpty() ? 4 : 0;
		}
	}
	return application.exec();
}
